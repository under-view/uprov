/*
 * MIT License
 *
 * Copyright (c) 2026-2027 Underview
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <sys/stat.h>

#include <linux/fs.h>

#include <libfdisk/libfdisk.h>
#include <udo/udo.h>

#include "device.h"

#define IS_GPT            0x4B
#define PARTLABEL_MAX     72
#define TABLE_TYPE_MAX    (1<<3)
#define PARTITIONS_MAX    (1<<7)
#define FSTYPE_MAX        (1<<8)
#define TYPE_CODE_STR_MAX (1<<6)
#define PART_NAME_MAX     (UDO_FILE_PATH_MAX+(1<<5))

/*
 * @brief Structure defining a single partition entry.
 *        For a caller given partitioned file.
 *
 * @member number        - Partition number.
 * @member start_sector  - The starting sector of a partition.
 * @member end_sector    - The final sector of a partition.
 * @member size_sector   - Amount of sectors a partition has.
 * @member logical       - Boolean indicating if a partition
 *                         is logical or not. Used for MBR.
 *                         Always false in the GPT case.
 * @member extended      - Boolean indicating if a partition
 *                         is extended or not. Used for MBR.
 *                         Always false in the GPT case.
 * @member fstype        - File system type of a partition.
 * @member partlabel     - GPT partition label of a partition.
 * @member fslabel       - File system label of a partition.
 * @member type          - Stores the partition type.
 *      @member code     - Stores partition type
 *                         (Linux, Linux extended, etc..)
 *                         in integer representation.
 *                         Used MBR based partition table types.
 *      @member code_str - Store partition type in string format.
 *                         GUID partition table type in string format.
 *                         Used GPT based partition table types.
 *                         https://wiki.archlinux.org/title/GPT_fdisk#Partition_type
 */
struct uprov_device_part
{
	size_t   number;
	uint64_t start_sector;
	uint64_t end_sector;
	uint64_t size_sector;
	uint8_t  logical;
	uint8_t  extended;
	char     fstype[FSTYPE_MAX];
	char     fslabel[FSLABEL_MAX];
	char     partlabel[PARTLABEL_MAX];
	union _type_code {
		uint32_t code;
		char     code_str[TYPE_CODE_STR_MAX];
	} type;
};


/*
 * @brief Structure storing everything required to partition a file.
 *
 * @member err         - Stores information about the error that occured
 *                       for the given context and may later be retrieved
 *                       by caller.
 * @member free        - If structure allocated with calloc(3) member will be
 *                       set to true. So that the api knows to call free(3) when
 *                       destroying the context.
 * @member parts       - Array of partitions for the given @fname.
 * @member fname       - File name of file to repartition in string format.
 * @member fname_end   - Keeps track of end of fname string. Used to
 *                       acquire current partition name and reset
 *                       to acquire file name.
 * @member ptable_type - Partition table type contained in @fname.
 * @member sector_sz   - Byte size of each sector in @fname.
 *                       Typically 512 bytes per sector.
 * @member part_count  - Size of @parts array. Amount of partitions
 *                       associated with the context.
 */
struct uprov_device
{
	struct udo_log_error_struct err;
	uint8_t                     free;
	struct uprov_device_part    parts[PARTITIONS_MAX];
	char                        fname[PART_NAME_MAX];
	int                         fname_end;
	char                        ptable_type[TABLE_TYPE_MAX];
	uint16_t                    sector_sz;
	size_t                      part_count;
};

/*****************************************
 * Start of global to C source functions *
 *****************************************/

struct p_device_fdisk
{
	struct fdisk_context   *ctx;
	struct fdisk_table     *table;
	struct fdisk_partition *part;
	struct fdisk_parttype  *parttype;
	uint8_t                dev_assign;
};


static void
p_device_fdisk_part_destroy (struct p_device_fdisk *fdisk)
{
	if (fdisk->parttype) {
		fdisk_unref_parttype(fdisk->parttype);
		fdisk->parttype = NULL;
	}

	if (fdisk->part) {
		fdisk_unref_partition(fdisk->part);
		fdisk->part = NULL;
	}
}


static void
p_device_fdisk_destroy (struct p_device_fdisk *fdisk)
{
	p_device_fdisk_part_destroy(fdisk);

	if (fdisk->table) {
		fdisk_unref_table(fdisk->table);
		fdisk->table = NULL;
	}

	if (fdisk->ctx) {
		if (fdisk->dev_assign)
			fdisk_deassign_device(fdisk->ctx, 1);
		fdisk_unref_context(fdisk->ctx);
		fdisk->ctx = NULL;
	}
}


static void UDO_UNUSED /* For debug purposes only */
p_device_fdisk_print_table (struct fdisk_context *ctx,
                            const size_t part_count)
{
	size_t p;

	struct fdisk_partition *pa = NULL;

	udo_log_warning("[total_sectors=%lu]\n", fdisk_get_nsectors(ctx));

	for (p = 0; p < part_count; p++) {
		fdisk_get_partition(ctx, p, &pa);
		if (!pa) continue;

		udo_log_info("partition[%u] = [partno=%zu, start=%ju, " \
		             "end=%ju, size=%ju%s%s%s]\n", \
		             p+1, fdisk_partition_get_partno(pa), \
		             (uintmax_t) fdisk_partition_get_start(pa), \
		             (uintmax_t) fdisk_partition_get_end(pa), \
		             (uintmax_t) fdisk_partition_get_size(pa), \
		             fdisk_partition_is_nested(pa) ? " nested" : "", \
		             fdisk_partition_is_freespace(pa) ? " freespace" : "", \
		             fdisk_partition_is_container(pa) ? " extended" : "");

		fdisk_unref_partition(pa); pa = NULL;
	}
}


static int
p_device_ask_callback (struct fdisk_context UDO_UNUSED *cxt,
                       struct fdisk_ask *ask,
                       void UDO_UNUSED *data)
{
	switch (fdisk_ask_get_type(ask)) {
		case FDISK_ASKTYPE_INFO:
			udo_log_info("%s\n", fdisk_ask_print_get_mesg(ask));
			break;

		case FDISK_ASKTYPE_WARNX:
			udo_log_warning("%s\n", fdisk_ask_print_get_mesg(ask));
			break;

		case FDISK_ASKTYPE_WARN:
			udo_log_error("%s\n", fdisk_ask_print_get_mesg(ask));
			errno = fdisk_ask_print_get_errno(ask);
			break;

		default:
			break;
	}

	return 0;
}

/***************************************
 * End of global to C source functions *
 ***************************************/


/******************************************
 * Start of uprov_device_create functions *
 ******************************************/

static int
p_device_create_with_fdisk (struct uprov_device *device,
                            const uint32_t ask_type)
{
	uint32_t p;
	uint8_t gpt;
	int err = -1;

	struct p_device_fdisk fdisk;

	struct fdisk_label *lb = NULL;

	char *fstype = NULL, *fslabel = NULL, *partlabel = NULL;

	memset(&fdisk, 0, sizeof(struct p_device_fdisk));

	fdisk.ctx = fdisk_new_context();
	if (!(fdisk.ctx)) {
		udo_log_error("fdisk_new_context failed\n");
		return -1;
	}

	fdisk_init_debug(ask_type);
	fdisk_disable_dialogs(fdisk.ctx, 1);
	fdisk_set_ask(fdisk.ctx, p_device_ask_callback, NULL);

	err = fdisk_assign_device(fdisk.ctx, device->fname, 0);
	if (err < 0) {
		udo_log_error("fdisk_assign_device('%s') failed\n", device->fname);
		p_device_fdisk_destroy(&fdisk);
		return -1;
	}

	fdisk.dev_assign = 1;

	lb = fdisk_get_label(fdisk.ctx, NULL);
	if (!lb) {
		udo_log_warning("No disk label found. Must be an empty file.\n");
		p_device_fdisk_destroy(&fdisk);
		return 0;
	}

	err = fdisk_get_partitions(fdisk.ctx, &(fdisk.table));
	if (err != 0) {
		udo_log_error("fdisk_get_partitions('%s') failed\n", device->fname);
		p_device_fdisk_destroy(&fdisk);
		return -1;
	}

	gpt = UDO_STRTOU(device->ptable_type);
	device->sector_sz = fdisk_get_sector_size(fdisk.ctx);
	device->part_count = fdisk_table_get_nents(fdisk.table);
	strncpy(device->ptable_type, fdisk_label_get_name(lb), TABLE_TYPE_MAX-1);

	for (p = 0; p < device->part_count; p++) {
		fdisk.part = fdisk_table_get_partition_by_partno(fdisk.table, p);

		device->parts[p].number = fdisk_partition_get_partno(fdisk.part) + 1;
		device->parts[p].start_sector = fdisk_partition_get_start(fdisk.part);
		device->parts[p].end_sector = fdisk_partition_get_end(fdisk.part);
		device->parts[p].size_sector = fdisk_partition_get_size(fdisk.part);

		/* Acquire fslabel of a partiton */
		fdisk_partition_to_string(fdisk.part, fdisk.ctx, \
					  FDISK_FIELD_FSLABEL, \
					  &fslabel);
		if (fslabel) {
			strncpy(device->parts[p].fslabel, \
				fslabel, FSLABEL_MAX);
			free(fslabel); fslabel = NULL;
		}

		/* Acquire fstype of a partition */
		fdisk_partition_to_string(fdisk.part, fdisk.ctx, \
		                          FDISK_FIELD_FSTYPE, \
		                          &fstype);
		if (fstype) {
			strncpy(device->parts[p].fstype, \
				fstype, FSTYPE_MAX);
			free(fstype); fstype = NULL;
		}

		fdisk.parttype = fdisk_partition_get_type(fdisk.part);

		if (gpt == IS_GPT) {
			strncpy(device->parts[p].type.code_str, \
				fdisk_parttype_get_string(fdisk.parttype), \
				TYPE_CODE_STR_MAX);

			fdisk_partition_to_string(fdisk.part, fdisk.ctx, \
						  FDISK_FIELD_NAME, \
						  &partlabel);
			if (partlabel) {
				strncpy(device->parts[p].partlabel, \
					partlabel, PARTLABEL_MAX);
				free(partlabel); partlabel = NULL;
			}
		} else {
			device->parts[p].type.code = \
				fdisk_parttype_get_code(fdisk.parttype);

			if (fdisk_partition_is_nested(fdisk.part)) {
				device->parts[p].logical = true;
			} else if (fdisk_partition_is_container(fdisk.part)) {
				device->parts[p].extended = true;
			}
		}

		p_device_fdisk_part_destroy(&fdisk);
	}

	p_device_fdisk_destroy(&fdisk);

	return 0;
}


struct uprov_device *
uprov_device_create (struct uprov_device *p_device,
                     const char *fname,
                     const uint32_t ask_type)
{
	int ret = -1;

	struct uprov_device *device = p_device;

	if (!fname) {
		udo_log_error("Incorrect data passed\n");
		return NULL;
	}

	if (!device) {
		device = calloc(1, sizeof(struct uprov_device));
		if (!device) {
			udo_log_error("calloc: %s\n", strerror(errno));
			return NULL;
		}
	}

	strncpy(&(device->fname[0]), fname, UDO_FILE_PATH_MAX - 1);
	device->fname_end = strnlen(device->fname, UDO_FILE_PATH_MAX);

	ret = p_device_create_with_fdisk(device, ask_type);
	if (ret == -1) {
		uprov_device_destroy(device);
		return NULL;
	}

	return device;
}

/****************************************
 * End of uprov_device_create functions *
 ****************************************/


/******************************************
 * Start of uprov_device_repart functions *
 ******************************************/

/*
 * Defined in section 5.3.1
 * https://uefi.org/specs/UEFI/2.10/05_GUID_Partition_Table_Format.html
 */
#define BACKUP_GPT_SECTORS 34
#define MBR_SECTOR_GAP (1<<11)

static int
p_device_create_part (struct uprov_device *device,
                      const uint8_t mbr,
                      const char **ret_part_string,
                      size_t *part_index,
                      uint8_t *extended_found)
{
	char temp[1<<10];

	size_t part_num = 0;

	int ti = 0, iter = 0;

	struct uprov_device_part *part = NULL;

	const char *part_string = *ret_part_string;

	while (*part_string != '\n') {

		switch (*part_string) {
			case ' ':
				part_string++;
				continue;
			case ':':
				switch (iter) {
					case 0: /* Partition number */
						part_num = (atoi(temp)-1) % PARTITIONS_MAX;
						part = &(device->parts[part_num]);

						if (part_index) {
							*part_index = part_num;
						} else {
							device->part_count++;
							part->number = part_num + 1;
						}

						break;
					case 1: /* Partition start sector */
						part->start_sector = atoll(temp);
						break;
					case 2: /* Partition sector size */
						part->size_sector = atoll(temp);
						break;
					case 3: /* Partition type code */
						if (mbr) {
							part->type.code = strtoul(temp, NULL, 16);
							if (*extended_found) {
								part->logical = 1;
							} else if (part->type.code == 0x85) {
								*extended_found = 1;
								part->extended = 1;
							}
						} else {
							memcpy(&(part->type.code_str[0]), \
								temp, TYPE_CODE_STR_MAX);
						}
						break;
					case 4: /* Partition file system type */
						memcpy(&(part->fstype[0]), temp, FSTYPE_MAX);
						break;
					case 5: /* Partition file system label */
						/* String NULL has as hash of 315 */
						memcpy(&(part->fslabel[0]), \
							(UDO_STRTOU(temp) == 315) ? \
							&(char){'\0'} : temp, \
							FSLABEL_MAX);
						if (!mbr) {
							memcpy(&(part->partlabel[0]), \
								(UDO_STRTOU(temp) == 315) ? \
								&(char){'\0'} : temp, \
								PARTLABEL_MAX);
						}
						break;
					default:
						break;
				}

				iter++; ti = 0;
				temp[ti] = '\0';

				break;
			default:
				temp[ti++] = *part_string;
				temp[ti] = '\0';
				break;
		}

		part_string++;
	}

	*ret_part_string = part_string;

	return 0;
}


static int
p_device_parse_part_string (struct uprov_device *device,
                            const char *part_string,
                            size_t *part_index)
{
	uint16_t word = 0;

	uint8_t mbr = 0, extended_found = 0;

	while (*part_string) {
		switch (*part_string) {
			case ' ':
			case '\n':
				part_string++;
				continue;
			default:
				word += *part_string;
				part_string++;
				break;
		}

		switch (word) {
			case 321: /* mbr */
				mbr = 1;
				word = 0;
				memcpy(&(device->ptable_type[0]),"mbr",sizeof("mbr"));
				break;
			case 331: /* gpt */
				word = 0;
				memcpy(&(device->ptable_type[0]),"gpt",sizeof("gpt"));
				break;
			case 369: /* PART: */
				p_device_create_part(device, mbr, &part_string, \
					part_index, &extended_found);

				if (part_index) /* Only want to iterate 1 partition */
					return 0;

				word = 0;
				break;
			case 498: /* PTABLE: */
				word = 0;
				break;
			default:
				break;
		}
	}

	return 0;
}


static void
p_device_parts_resize_mbr (struct uprov_device *device,
                           struct fdisk_context *ctx,
                           const size_t part_index,
                           const uint64_t total_sectors)
{
	size_t p, p2, epdx = 0;

	bool extended_found = false;

	for (p = part_index; p < device->part_count; p++) {
		p2 = p + 1;

		fdisk_delete_partition(ctx, p);

		device->parts[p].end_sector = \
			device->parts[p].start_sector + \
			device->parts[p].size_sector - 1;

		device->parts[p2].end_sector = \
			device->parts[p2].start_sector + \
			device->parts[p2].size_sector - 1;

		device->parts[p2].start_sector = (extended_found) ? \
			device->parts[p].start_sector + \
			device->parts[p].size_sector + \
			MBR_SECTOR_GAP : device->parts[p].end_sector + 1;

		/* If extended partition type code found. */
		if (device->parts[p].extended) {
			epdx = p; extended_found = true;

			device->parts[p2].start_sector = \
				device->parts[p].start_sector + MBR_SECTOR_GAP;
		}
	}

	/*
	 * Resize final partition to end of drive and
	 * last extended partition to the end of the drive.
	 */
	p--;

	device->parts[p].size_sector = \
		total_sectors - device->parts[p].start_sector;

	device->parts[p].end_sector = \
		device->parts[p].start_sector + \
		device->parts[p].size_sector - 1;

	if (extended_found) {
		device->parts[epdx].size_sector = \
			total_sectors - device->parts[epdx].start_sector;
		device->parts[epdx].end_sector = total_sectors;
	}
}


static void
p_device_parts_resize_gpt (struct uprov_device *device,
                           struct fdisk_context *ctx,
                           const size_t part_index,
                           const uint64_t total_sectors)
{
	size_t p, p2;

	for (p = part_index; p < device->part_count; p++) {
		p2 = p + 1;

		fdisk_delete_partition(ctx, p);

		device->parts[p].end_sector = \
			device->parts[p].start_sector + \
			device->parts[p].size_sector - 1;

		device->parts[p2].start_sector = \
			device->parts[p].end_sector + 1;

		device->parts[p2].end_sector = \
			device->parts[p2].start_sector + \
			device->parts[p2].size_sector - 1;
	}

	/*
	 * Resize final partition to end of drive.
	 */
	p--;

	device->parts[p].size_sector = \
		(total_sectors - BACKUP_GPT_SECTORS) - \
		device->parts[p].start_sector;

	device->parts[p].end_sector = \
		device->parts[p].start_sector + \
		device->parts[p].size_sector;
}


int
uprov_device_repart_wholedisk (struct uprov_device *device,
                               const char *part_string,
                               const uint32_t ask_type)
{
	size_t p;
	int err = -1;
	uint8_t gpt = 0;
	struct p_device_fdisk fdisk;

	if (!device || !part_string) {
		udo_log_error("Incorrect data passed\n");
		return -1;
	}

	err = p_device_parse_part_string(device, part_string, NULL);
	if (err == -1)
		return -1;

	memset(&fdisk, 0, sizeof(struct p_device_fdisk));

	fdisk.ctx = fdisk_new_context();
	if (!(fdisk.ctx)) {
		udo_log_set_error(device, UDO_LOG_ERR_UNCOMMON, \
				"fdisk_new_context failed");
		return -1;
	}

	fdisk_init_debug(ask_type);
	fdisk_disable_dialogs(fdisk.ctx, 1);
	fdisk_set_ask(fdisk.ctx, p_device_ask_callback, NULL);

	fdisk.part = fdisk_new_partition();
	if (!(fdisk.part)) {
		udo_log_set_error(device, UDO_LOG_ERR_UNCOMMON, \
			"Failed to get new partition context.");
		p_device_fdisk_destroy(&fdisk);
		return -1;
	}

	fdisk.parttype = fdisk_new_parttype();
	if (!(fdisk.parttype)) {
		udo_log_set_error(device, UDO_LOG_ERR_UNCOMMON, \
			"Failed to get new partition type context.");
		p_device_fdisk_destroy(&fdisk);
		return -1;
	}

	err = fdisk_assign_device(fdisk.ctx, device->fname, 0);
	if (err < 0) {
		udo_log_set_error(device, UDO_LOG_ERR_UNCOMMON, \
			"fdisk_assign_device('%s') failed.", device->fname);
		p_device_fdisk_destroy(&fdisk);
		return -1;
	}

	fdisk.dev_assign = 1;

	gpt = UDO_STRTOU(device->ptable_type);

	err = fdisk_create_disklabel(fdisk.ctx, device->ptable_type);
	if (err < 0) {
		udo_log_set_error(device, UDO_LOG_ERR_UNCOMMON, \
				"Failed to create disk label '%s'.", \
				device->ptable_type);
		p_device_fdisk_destroy(&fdisk);
		return -1;
	}

	device->sector_sz = fdisk_get_sector_size(fdisk.ctx);

	for (p = 0; p < device->part_count; p++) {
		fdisk_reset_partition(fdisk.part);

		/* Defaults */
		fdisk_partition_set_partno(fdisk.part, p);
		fdisk_partition_start_follow_default(fdisk.part, 1);
		fdisk_partition_end_follow_default(fdisk.part, 0);
		fdisk_partition_partno_follow_default(fdisk.part, 1);
		fdisk_partition_size_explicit(fdisk.part, 1);

		fdisk_partition_set_type(fdisk.part, fdisk.parttype);
		fdisk_partition_set_start(fdisk.part, device->parts[p].start_sector);
		fdisk_partition_set_size(fdisk.part, device->parts[p].size_sector);

		if (gpt == IS_GPT) {
			fdisk_parttype_set_typestr(fdisk.parttype, \
				device->parts[p].type.code_str);
			fdisk_partition_set_name(fdisk.part, \
				device->parts[p].partlabel);
		} else {
			fdisk_parttype_set_code(fdisk.parttype, \
				device->parts[p].type.code);
		}

		err = fdisk_add_partition(fdisk.ctx, fdisk.part, NULL);
		if (err) {
			udo_log_set_error(device, UDO_LOG_ERR_UNCOMMON, \
					"fdisk_add_partition: failed " \
					"to add partition '%d'", p+1);
			p_device_fdisk_destroy(&fdisk);
			return -1;
		}

		device->parts[p].end_sector = fdisk_partition_get_end(fdisk.part);
	}

	err = fdisk_write_disklabel(fdisk.ctx);
	if (err < 0) {
		p_device_fdisk_destroy(&fdisk);
		return -1;
	}

	p_device_fdisk_destroy(&fdisk);

	return 0;
}


int
uprov_device_repart_part (struct uprov_device *device,
                          const char *part_string,
                          const uint32_t ask_type)
{
	size_t p;
	int err = -1;
	uint8_t gpt = 0;
	size_t part_index = 0;
	uint64_t total_sectors = 0;
	struct p_device_fdisk fdisk;

	if (!device || !part_string) {
		udo_log_error("Incorrect data passed\n");
		return -1;
	}

	err = p_device_parse_part_string(device, part_string, &part_index);
	if (err == -1)
		return -1;

	memset(&fdisk, 0, sizeof(fdisk));

	fdisk.ctx = fdisk_new_context();
	if (!(fdisk.ctx)) {
		udo_log_set_error(device, UDO_LOG_ERR_UNCOMMON, \
				"fdisk_new_context failed");
		return -1;
	}

	fdisk.part = fdisk_new_partition();
	if (!(fdisk.part)) {
		udo_log_set_error(device, UDO_LOG_ERR_UNCOMMON, \
			"Failed to get new partition context.");
		p_device_fdisk_destroy(&fdisk);
		return -1;
	}

	fdisk.parttype = fdisk_new_parttype();
	if (!(fdisk.parttype)) {
		udo_log_set_error(device, UDO_LOG_ERR_UNCOMMON, \
			"Failed to get new partition type context.");
		p_device_fdisk_destroy(&fdisk);
		return -1;
	}

	fdisk_init_debug(ask_type);
	fdisk_disable_dialogs(fdisk.ctx, 1);
	fdisk_set_ask(fdisk.ctx, p_device_ask_callback, NULL);

	err = fdisk_assign_device(fdisk.ctx, device->fname, 0);
	if (err < 0) {
		udo_log_set_error(device, UDO_LOG_ERR_UNCOMMON, \
			"fdisk_assign_device('%s') failed", device->fname);
		p_device_fdisk_destroy(&fdisk);
		return -1;
	}

	gpt = UDO_STRTOU(device->ptable_type);

	/* Protects MBR & GPT sectors from being wiped */
	fdisk_enable_bootbits_protection(fdisk.ctx, 1);

	p = part_index;
	gpt = UDO_STRTOU(device->ptable_type);
	total_sectors = fdisk_get_nsectors(fdisk.ctx);

	if (gpt == IS_GPT) {
		p_device_parts_resize_gpt(device, fdisk.ctx, p, total_sectors);
	} else {
		p_device_parts_resize_mbr(device, fdisk.ctx, p, total_sectors);
	}

	for (; p < device->part_count; p++) {
		fdisk_reset_partition(fdisk.part);

		/* Defaults */
		fdisk_partition_start_follow_default(fdisk.part, 1);
		fdisk_partition_end_follow_default(fdisk.part, 0);
		fdisk_partition_partno_follow_default(fdisk.part, 1);
		fdisk_partition_size_explicit(fdisk.part, 1);

		fdisk_partition_set_type(fdisk.part, fdisk.parttype);
		fdisk_partition_set_start(fdisk.part, device->parts[p].start_sector);
		fdisk_partition_set_size(fdisk.part, device->parts[p].size_sector);

		if (gpt == IS_GPT) {
			fdisk_parttype_set_typestr(fdisk.parttype, \
				device->parts[p].type.code_str);
			fdisk_partition_set_name(fdisk.part, \
				device->parts[p].partlabel);
		} else {
			fdisk_parttype_set_code(fdisk.parttype, \
				device->parts[p].type.code);
		}

		err = fdisk_add_partition(fdisk.ctx, fdisk.part, NULL);
		if (err) {
			udo_log_set_error(device, UDO_LOG_ERR_UNCOMMON, \
			                  "fdisk_add_partition: failed " \
			                  "to add partition '%d'", p+1);
			p_device_fdisk_destroy(&fdisk);
			return -1;
		}
	}

	err = fdisk_write_disklabel(fdisk.ctx);
	if (err < 0) {
		p_device_fdisk_destroy(&fdisk);
		return -1;
	}

	p_device_fdisk_destroy(&fdisk);

	return 0;
}


int
uprov_device_repart_last (struct uprov_device *device,
                          const uint32_t ask_type)
{
	int err;
	size_t part_index = 0, p;
	uint64_t total_sectors = 0;
	struct p_device_fdisk fdisk;

	if (!device) {
		udo_log_error("Incorrect data passed\n");
		return -1;
	}

	memset(&fdisk, 0, sizeof(fdisk));

	fdisk.ctx = fdisk_new_context();
	if (!(fdisk.ctx)) {
		udo_log_set_error(device, UDO_LOG_ERR_UNCOMMON, \
				"fdisk_new_context failed");
		return -1;
	}

	fdisk.part = fdisk_new_partition();
	if (!(fdisk.part)) {
		udo_log_set_error(device, UDO_LOG_ERR_UNCOMMON, \
			"Failed to get new partition context.");
		p_device_fdisk_destroy(&fdisk);
		return -1;
	}

	fdisk_init_debug(ask_type);
	fdisk_disable_dialogs(fdisk.ctx, 1);
	fdisk_set_ask(fdisk.ctx, p_device_ask_callback, NULL);

	err = fdisk_assign_device(fdisk.ctx, device->fname, 0);
	if (err < 0) {
		udo_log_set_error(device, UDO_LOG_ERR_UNCOMMON, \
			"fdisk_assign_device('%s') failed", device->fname);
		p_device_fdisk_destroy(&fdisk);
		return -1;
	}

	/* Protects MBR & GPT sectors from being wiped */
	fdisk_enable_bootbits_protection(fdisk.ctx, 1);
	fdisk_partition_size_explicit(fdisk.part, 1);
	fdisk_partition_start_follow_default(fdisk.part, 0);
	fdisk_partition_end_follow_default(fdisk.part, 0);

	if ((uint8_t)UDO_STRTOU(device->ptable_type) != IS_GPT) {
		for (p=0;p<device->part_count;p++) {
			if (device->parts[p].extended) {
				part_index = p;
				break;
			}
		}

		fdisk_partition_get_max_size(fdisk.ctx, part_index, &total_sectors);
		fdisk_partition_set_size(fdisk.part, total_sectors);
		err = fdisk_set_partition(fdisk.ctx, part_index, fdisk.part);
		if (err) {
			udo_log_set_error(device, UDO_LOG_ERR_UNCOMMON, \
					  "fdisk_set_partition: failed " \
					  "to resize extended partition '%d'", \
					  part_index+1);
			return -1;
		}
	}

	part_index = device->part_count - 1;
	fdisk_partition_get_max_size(fdisk.ctx, part_index, &total_sectors);
	fdisk_partition_set_size(fdisk.part, total_sectors);
	err = fdisk_set_partition(fdisk.ctx, part_index, fdisk.part);
	if (err) {
		udo_log_set_error(device, UDO_LOG_ERR_UNCOMMON, \
				  "fdisk_set_partition: failed " \
		                  "to resize last partition '%d'", \
		                  part_index+1);
		p_device_fdisk_destroy(&fdisk);
		return -1;
	}

	err = fdisk_write_disklabel(fdisk.ctx);
	if (err < 0) {
		p_device_fdisk_destroy(&fdisk);
		return -1;
	}

	p_device_fdisk_destroy(&fdisk);

	return 0;
}

/****************************************
 * End of uprov_device_repart functions *
 ****************************************/


/***************************************
 * Start of uprov_device_get functions *
 ***************************************/

const char *
uprov_device_get_fname (struct uprov_device *device)
{
	if (!device)
		return NULL;

	if (!(*device->fname)) {
		udo_log_set_error(device, UDO_LOG_ERR_UNCOMMON, \
		                  "File name not found.");
		return NULL;
	}

	*(((char*)device->fname)+device->fname_end) = '\0';

	return device->fname;
}


const char *
uprov_device_get_ptable_type (struct uprov_device *device)
{
	if (!device)
		return NULL;

	if (!(*device->ptable_type)) {
		udo_log_set_error(device, UDO_LOG_ERR_UNCOMMON, \
		                  "Partition table type name not found.");
		return NULL;
	}

	return device->ptable_type;
}


uint16_t
uprov_device_get_sector_sz (struct uprov_device *device)
{
	if (!device)
		return UINT16_MAX;

	return device->sector_sz;
}


size_t
uprov_device_get_part_count (struct uprov_device *device)
{
	if (!device)
		return (size_t)-1;

	return device->part_count;
}

/*************************************
 * End of uprov_device_get functions *
 *************************************/


/********************************************
 * Start of uprov_device_get_part functions *
 ********************************************/

static uint8_t
p_uprov_device_check_part_index (struct uprov_device *device,
                                 const size_t part_index)
{
	if (part_index >= device->part_count) {
		udo_log_set_error(device, UDO_LOG_ERR_UNCOMMON, \
		                  "part_index(%lu) larger than part_count(%lu).", \
		                  part_index, device->part_count);
		return 1;
	}

	return 0;
}


static uint8_t
p_uprov_device_check_is_gpt (struct uprov_device *device)
{
	if ((uint8_t)UDO_STRTOU(device->ptable_type) != IS_GPT) {
		udo_log_set_error(device, UDO_LOG_ERR_UNCOMMON, \
		                  "Not a GPT disk.");
		return 1;
	}

	return 0;
}


static uint8_t
p_uprov_device_check_mbr (struct uprov_device *device)
{
	if ((uint8_t)UDO_STRTOU(device->ptable_type) == IS_GPT) {
		udo_log_set_error(device, UDO_LOG_ERR_UNCOMMON, \
		                  "Not an MBR disk.");
		return 1;
	}

	return 0;
}


static const char *
p_device_get_part_name_format (const char *fname)
{
	uint32_t var = 0;

	while (*fname) {
		var += (uint32_t) *fname;
		switch (var) {
			case 617: /* /dev/hd */
			case 628: /* /dev/sd */
			case 631: /* /dev/vd */
				return "%d";
			case 851: /* /dev/nvme */
			case 855: /* /dev/loop  */
			case 1043: /* /dev/mmcblk  */
				return "p%d";
			default:
				break;
		}

		fname++;
	}

	return "%d";
}


size_t
uprov_device_get_part_num (struct uprov_device *device,
                           const size_t part_index)
{
	if (!device || \
	    p_uprov_device_check_part_index(device, part_index))
	{
		return (size_t)-1;
	}

	return device->parts[part_index].number;
}


const char *
uprov_device_get_part_name (struct uprov_device *device,
                            const size_t part_index)
{
	void *place_data = NULL;

	if (!device || \
	    p_uprov_device_check_part_index(device, part_index))
	{
		return NULL;
	}

	place_data = ((char *) device->fname) + device->fname_end;
	memset(place_data, 0, (1<<5));

	snprintf(place_data, (1<<5), \
		p_device_get_part_name_format(device->fname), \
		device->parts[part_index].number);

	return device->fname;
}


uint64_t
uprov_device_get_part_start_sector (struct uprov_device *device,
                                    const size_t part_index)
{
	if (!device || \
	    p_uprov_device_check_part_index(device, part_index))
	{
		return UINT64_MAX;
	}

	return device->parts[part_index].start_sector;
}


uint64_t
uprov_device_get_part_end_sector (struct uprov_device *device,
                                  const size_t part_index)
{
	if (!device || \
	    p_uprov_device_check_part_index(device, part_index))
	{
		return UINT64_MAX;
	}

	return device->parts[part_index].end_sector;
}


uint64_t
uprov_device_get_part_size_sector (struct uprov_device *device,
                                   const size_t part_index)
{
	if (!device || \
	    p_uprov_device_check_part_index(device, part_index))
	{
		return UINT64_MAX;
	}

	return device->parts[part_index].size_sector;
}


uint64_t
uprov_device_get_part_size_bytes (struct uprov_device *device,
                                  const size_t part_index)
{
	if (!device || \
	    p_uprov_device_check_part_index(device, part_index))
	{
		return UINT64_MAX;
	}

	return device->parts[part_index].size_sector * device->sector_sz;
}


uint64_t
uprov_device_get_part_size_kilobytes (struct uprov_device *device,
                                      const size_t part_index)
{
	if (!device || \
	    p_uprov_device_check_part_index(device, part_index))
	{
		return UINT64_MAX;
	}

	return (device->parts[part_index].size_sector * \
			device->sector_sz) / 1024;
}


uint64_t
uprov_device_get_part_size_megabytes (struct uprov_device *device,
                                      const size_t part_index)
{
	if (!device || \
	    p_uprov_device_check_part_index(device, part_index))
	{
		return UINT64_MAX;
	}

	return (device->parts[part_index].size_sector * \
			device->sector_sz) / 1024 / 1024;
}


uint64_t
uprov_device_get_part_size_gigabytes (struct uprov_device *device,
                                      const size_t part_index)
{
	if (!device || \
	    p_uprov_device_check_part_index(device, part_index))
	{
		return UINT64_MAX;
	}

	return (device->parts[part_index].size_sector * \
		device->sector_sz) / 1024 / 1024 / 1024;
}


uint8_t
uprov_device_get_part_logical (struct uprov_device *device,
                               const size_t part_index)
{
	if (!device || \
	    p_uprov_device_check_mbr(device) || \
	    p_uprov_device_check_part_index(device, part_index))
	{
		return UINT8_MAX;
	}

	return device->parts[part_index].logical;
}


uint8_t
uprov_device_get_part_extended (struct uprov_device *device,
                                const size_t part_index)
{
	if (!device || \
	    p_uprov_device_check_mbr(device) || \
	    p_uprov_device_check_part_index(device, part_index))
	{
		return UINT8_MAX;
	}

	return device->parts[part_index].extended;
}


const char *
uprov_device_get_part_fstype (struct uprov_device *device,
                              const size_t part_index)
{
	if (!device || \
	    p_uprov_device_check_part_index(device, part_index))
	{
		return NULL;
	}

	if (!(*device->parts[part_index].fstype)) {
		udo_log_set_error(device, UDO_LOG_ERR_UNCOMMON, \
		                  "File system type not set.");
		return NULL;
	}

	return device->parts[part_index].fstype;
}


const char *
uprov_device_get_part_fslabel (struct uprov_device *device,
                               const size_t part_index)
{
	if (!device || \
	    p_uprov_device_check_part_index(device, part_index))
	{
		return NULL;
	}

	if (!(*device->parts[part_index].fslabel)) {
		udo_log_set_error(device, UDO_LOG_ERR_UNCOMMON, \
		                  "File system label not set.");
		return NULL;
	}

	return device->parts[part_index].fslabel;
}


const char *
uprov_device_get_part_partlabel (struct uprov_device *device,
                                 const size_t part_index)
{
	if (!device || \
	    p_uprov_device_check_is_gpt(device) || \
	    p_uprov_device_check_part_index(device, part_index))
	{
		return NULL;
	}

	if (!(*device->parts[part_index].partlabel)) {
		udo_log_set_error(device, UDO_LOG_ERR_UNCOMMON, \
		                  "GPT PARTLABEL not set.");
		return NULL;
	}

	return device->parts[part_index].partlabel;
}


uint32_t
uprov_device_get_part_type_code (struct uprov_device *device,
                                 const size_t part_index)
{
	if (!device || \
	    p_uprov_device_check_mbr(device) || \
	    p_uprov_device_check_part_index(device, part_index))
	{
		return UINT32_MAX;
	}

	return device->parts[part_index].type.code;
}


const char *
uprov_device_get_part_type_code_string (struct uprov_device *device,
                                        const size_t part_index)
{
	if (!device || \
	    p_uprov_device_check_is_gpt(device) || \
	    p_uprov_device_check_part_index(device, part_index))
	{
		return NULL;
	}

	if (!(*device->parts[part_index].type.code_str)) {
		udo_log_set_error(device, UDO_LOG_ERR_UNCOMMON, \
		                  "GPT partition type code not set.");
		return NULL;
	}

	return device->parts[part_index].type.code_str;
}

/******************************************
 * End of uprov_device_get_part functions *
 ******************************************/


/*******************************************
 * Start of uprov_device_destroy functions *
 *******************************************/

void
uprov_device_destroy (struct uprov_device *device)
{
	if (!device)
		return;

	if (device->free) {
		free(device);
	} else {
		memset(device, 0, sizeof(struct uprov_device));
	}
}


void
uprov_device_destroy_parts (struct uprov_device *device)
{
	if (!device)
		return;

	device->part_count = 0;
	memset(&(device->parts[0]), 0, sizeof(device->parts));
	memset(&(device->ptable_type[0]), 0, sizeof(device->ptable_type));
}

/*****************************************
 * End of uprov_device_destroy functions *
 *****************************************/


/****************************************************
 * Start of non struct uprov_device param functions *
 ****************************************************/

int
uprov_device_get_sizeof (void)
{
	return sizeof(struct uprov_device);
}


size_t
uprov_device_str_to_bytes (char *size)
{
	int end = 0;
	size_t bytes = 0;

	if (!size) {
		udo_log_error("Incorrect data passed\n");
		return (size_t)-1;
	}

	end = strnlen(size, 64) - 1;

	switch (*(size+end)) {
		case 'G':
			*(size+end) = '\0';
			bytes = strtol(size, NULL, 10) * 1024 * 1024 * 1024;
			break;
		case 'M':
			*(size+end) = '\0';
			bytes = strtol(size, NULL, 10) * 1024 * 1024;
			break;
		case 'K':
			*(size+end) = '\0';
			bytes = strtol(size, NULL, 10) * 1024;
			break;
		default:
			bytes = strtol(size, NULL, 10);
			break;
	}

	return bytes;
}

/**************************************************
 * End of non struct uprov_device param functions *
 **************************************************/
