.. default-domain:: C

device (Device)
===============

Header: uprov/device.h

Table of contents (click to go)
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

======
Macros
======

=====
Enums
=====

======
Unions
======

=======
Structs
=======

1. :c:struct:`uprov_device_part`
#. :c:struct:`uprov_device`

=========
Functions
=========

1. :c:func:`uprov_device_create`
#. :c:func:`uprov_device_repart_wholedisk`
#. :c:func:`uprov_device_repart_part`
#. :c:func:`uprov_device_get_fname`
#. :c:func:`uprov_device_get_fname_fd`
#. :c:func:`uprov_device_get_ptable_type`
#. :c:func:`uprov_device_get_sector_sz`
#. :c:func:`uprov_device_get_part_count`
#. :c:func:`uprov_device_get_part_num`
#. :c:func:`uprov_device_get_part_name`
#. :c:func:`uprov_device_get_part_start_sector`
#. :c:func:`uprov_device_get_part_end_sector`
#. :c:func:`uprov_device_get_part_size_sector`
#. :c:func:`uprov_device_get_part_size_bytes`
#. :c:func:`uprov_device_get_part_size_kilobytes`
#. :c:func:`uprov_device_get_part_size_megabytes`
#. :c:func:`uprov_device_get_part_size_gigabytes`
#. :c:func:`uprov_device_get_part_logical`
#. :c:func:`uprov_device_get_part_extended`
#. :c:func:`uprov_device_get_part_fstype`
#. :c:func:`uprov_device_get_part_fslabel`
#. :c:func:`uprov_device_get_part_partlabel`
#. :c:func:`uprov_device_get_part_type_code`
#. :c:func:`uprov_device_get_part_type_code_string`
#. :c:func:`uprov_device_destroy`
#. :c:func:`uprov_device_destroy_parts`
#. :c:func:`uprov_device_get_sizeof`
#. :c:func:`uprov_device_str_to_bytes`

API Documentation
~~~~~~~~~~~~~~~~~

===========================
uprov_device_part (private)
===========================

| Structure defining a single partition entry.
| For a caller given partitioned file.

.. c:struct:: uprov_device_part

	.. c:member::
		size_t number;
		uint64_t start_sector;
		uint64_t end_sector;
		uint64_t sector_size;
		uint8_t logical;
		uint8_t extended;
		char fstype[FSTYPE_MAX];
		char fslabel[FSLABEL_MAX];
		char partlabel[PARTLABEL_MAX];

	.. c:union:: type

		.. c:member::
			uint32_t code;
			char code_str[TYPE_CODE_STR_MAX];

	:c:member:`number`
		| Partition number.

	:c:member:`start_sector`
		| The starting sector of a partition.

	:c:member:`end_sector`
		| The final sector of a partition.

	:c:member:`sector_size`
		| Amount of sectors a partition has.

	:c:member:`logical`
		| Boolean indicating if a partition
		| is logical or not. Used for MBR.
		| Always false in the GPT case.

	:c:member:`extended`
		| Boolean indicating if a partition
		| is extended or not. Used for MBR.
		| Always false in the GPT case.

	:c:member:`fstype`
		| File system type of a partition.

	:c:member:`partlabel`
		| GPT partition label of a partition.

	:c:member:`fslabel`
		| File system label of a partition.

	:c:member:`type`
		| Stores the partition type.

		:c:member:`code`
			| Stores partition type
			| (Linux, Linux extended, etc..)
			| in integer representation.
			| Used MBR based partition table types.

		:c:member:`code_str`
			| Store partition type in string format.
			| GUID partition table type in string format.
			| Used GPT based partition table types.
			| `GPT_fdisk#Partition_type`_

======================
uprov_device (private)
======================

| Structure storing everything required to partition a file.

.. c:struct:: uprov_device

	.. c:member::
		struct udo_log_error_struct err;
		uint8_t free;
		struct uprov_device_part parts[PARTITIONS_MAX];
		char fname[PART_NAME_MAX];
		int fname_fd;
		int fname_end;
		char ptable_type[TABLE_TYPE_MAX];
		uint16_t sector_sz;
		size_t part_count;

	:c:member:`err`
		| Stores information about the error that occured
		| for the given context and may later be retrieved
		| by caller.

	:c:member:`free`
		| If structure allocated with `calloc(3)`_ member will be
		| set to true. So that the api knows to call `free(3)`_ when
		| destroying the context.

	:c:member:`parts`
		| Array of partitions for the given ``fname``.

	:c:member:`fname`
		| File name of file to repartition in string format.

	:c:member:`fname_fd`
		| ``fname`` open file descriptor.

	:c:member:`fname_end`
		| Keeps track of end of fname string. Used to
		| acquire current partition name and reset
		| to acquire file name.

	:c:member:`ptable_type`
		| Partition table type contained in ``fname``.

	:c:member:`sector_sz`
		| Byte size of each sector in ``fname``.
		| Typically ``512`` bytes per sector.

	:c:member:`part_count`
		| Size of ``parts`` array. Amount of partitions
		| associated with the context.

=========================================================================================================================================

===================
uprov_device_create
===================

.. c:function:: struct uprov_device *uprov_device_create(struct uprov_device *device, const char *fname, const uint32_t ask_type);

| Given a file parse with libfdisk and populate
| it's partitions in a ``struct`` :c:struct:`uprov_device` context.
|
| If empty file given function returns pointer to an
| unpopulate ``struct`` :c:struct:`uprov_device`. Caller will later
| need to make a call to :c:func:`uprov_device_repart_wholedisk`
| to populate the ``struct`` :c:struct:`uprov_device` and create the disk.

	.. list-table::
		:header-rows: 1

		* - Param
		  - Decription
		* - device
		  - | May be ``NULL`` or a pointer to a ``struct`` :c:struct:`uprov_device`.
		    | If ``NULL`` memory will be allocated and return to
		    | caller. If not ``NULL`` address passed will be used
		    | to store the newly created ``struct`` :c:struct:`uprov_device`
		    | context.
		* - fname
		  - | Pointer to string storing absolute path to file
		    | to associate with a ``struct`` :c:struct:`uprov_device` context.
		* - ask_type
		  - | Must pass an `enum fdisk_ask_type`_ enumerator.
		    | Used for libfdisk debug output.

	Returns:
		| **on success:** Pointer to a ``struct`` :c:struct:`uprov_device`
		| **on failure:** ``NULL``

=========================================================================================================================================

=============================
uprov_device_repart_wholedisk
=============================

.. c:function:: int uprov_device_repart_wholedisk(struct uprov_device *device, const char *part_string, const uint32_t ask_type);

| Repartition file with caller defined partition information.

	1. PARTITION_NUMBER
	#. START_SECTOR
	#. SIZE_SECTORS
	#. PARTITION_TYPE_CODE
	#. FILE_SYSTEM_TYPE
	#. FILE_SYSTEM_LABEL (Space character unsupported)

	| Acceptable format:

	.. code-block::

		PTABLE: mbr
		PART: 1:2:3:4:5:6:
		PART: 1:2:3:4:5:6:
		PART: 1:2:3:4:5:6:

		PTABLE: gpt
		PART: 1:2:3:4:5:6:
		PART: 1:2:3:4:5:6:
		PART: 1:2:3:4:5:6:

	.. list-table::
		:header-rows: 1

		* - Param
		  - Decription
		* - device
		  - | Pointer to a valid ``struct`` :c:struct:`uprov_device`.
		* - part_string
		  - | String used to determine how to repartition disk.
		* - ask_type
		  - | Must pass an `enum fdisk_ask_type`_ enumerator.
		    | Used for libfdisk debug output.

	Returns:
		| **on success:** 0
		| **on failure:** -1

=========================================================================================================================================

========================
uprov_device_repart_part
========================

.. c:function:: int uprov_device_repart_part(struct uprov_device *device, const char *part_string, const uint32_t ask_type);

| Repartition file with caller defined partition information.

	1. PARTITION_NUMBER
	#. START_SECTOR
	#. SIZE_SECTORS
	#. PARTITION_TYPE_CODE
	#. FILE_SYSTEM_TYPE
	#. FILE_SYSTEM_LABEL (Space character unsupported)

	| Acceptable format:

	.. code-block::

		PART: 1:2:3:4:5:6:

	.. list-table::
		:header-rows: 1

		* - Param
		  - Decription
		* - device
		  - | Pointer to a valid ``struct`` :c:struct:`uprov_device`.
		* - part_string
		  - | String used to determine how to repartition disk.
		* - ask_type
		  - | Must pass an `enum fdisk_ask_type`_ enumerator.
		    | Used for libfdisk debug output.

	Returns:
		| **on success:** 0
		| **on failure:** -1

=========================================================================================================================================

======================
uprov_device_get_fname
======================

.. c:function:: const char *uprov_device_get_fname(struct uprov_device *device);

| Returns absolute path to file in string format.

	.. list-table::
		:header-rows: 1

		* - Param
		  - Decription
		* - device
		  - | Pointer to a valid ``struct`` :c:struct:`uprov_device`.

	Returns:
		| **on success:** Absolute path to partitioned file
		| **on failure:** ``NULL``

=========================================================================================================================================

=========================
uprov_device_get_fname_fd
=========================

.. c:function:: int uprov_device_get_fname_fd(struct uprov_device *device);

| Returns file descriptor associated
| with open file passed to :c:func:`uprov_device_create`
| function.

	.. list-table::
		:header-rows: 1

		* - Param
		  - Decription
		* - device
		  - | Pointer to a valid ``struct`` :c:struct:`uprov_device`.

	Returns:
		| **on success:** Open file descriptor
		| **on failure:** -1

=========================================================================================================================================

============================
uprov_device_get_ptable_type
============================

.. c:function:: const char *uprov_device_get_ptable_type(struct uprov_device *device);

| Returns partition table type in string format.

	.. list-table::
		:header-rows: 1

		* - Param
		  - Decription
		* - device
		  - | Pointer to a valid ``struct`` :c:struct:`uprov_device`.

	Returns:
		| **on success:** Partition table type
		| **on failure:** ``NULL``

=========================================================================================================================================

==========================
uprov_device_get_sector_sz
==========================

.. c:function:: uint16_t uprov_device_get_sector_sz(struct uprov_device *device);

| Returns byte size of each sector
| in caller defined file.
|
| Typically ``512`` bytes per sector.

	.. list-table::
		:header-rows: 1

		* - Param
		  - Decription
		* - device
		  - | Pointer to a valid ``struct`` :c:struct:`uprov_device`.

	Returns:
		| **on success:** Byte size of each sector
		| **on failure:** ``(uint16_t)-1`` or ``UINT16_MAX``

=========================================================================================================================================

===========================
uprov_device_get_part_count
===========================

.. c:function:: size_t uprov_device_get_part_count(struct uprov_device *device);

| Returns number of partitions associated with context.

	.. list-table::
		:header-rows: 1

		* - Param
		  - Decription
		* - device
		  - | Pointer to a valid ``struct`` :c:struct:`uprov_device`.

	Returns:
		| **on success:** Amount of partitions in context
		| **on failure:** ``(size_t)-1``

=========================================================================================================================================

=========================
uprov_device_get_part_num
=========================

.. c:function:: size_t uprov_device_get_part_num(struct uprov_device *device, const size_t part_index);

| Returns partition number.
| It's generally ``part_index`` **+ 1**.

	.. list-table::
		:header-rows: 1

		* - Param
		  - Decription
		* - device
		  - | Pointer to a valid ``struct`` :c:struct:`uprov_device`.
		* - part_index
		  - | Must pass valid partition index value.

	Returns:
		| **on success:** Partition number
		| **on failure:** ``(size_t)-1``

=========================================================================================================================================

==========================
uprov_device_get_part_name
==========================

.. c:function:: const char *uprov_device_get_part_name(struct uprov_device *device, const size_t part_index);

| Returns a logical partition name of partitioned file.

	.. list-table::
		:header-rows: 1

		* - Param
		  - Decription
		* - device
		  - | Pointer to a valid ``struct`` :c:struct:`uprov_device`.
		* - part_index
		  - | Must pass valid partition index value.

	Returns:
		| **on success:** Logical partition name
		| **on failure:** ``NULL``

=========================================================================================================================================

==================================
uprov_device_get_part_start_sector
==================================

.. c:function:: uint64_t uprov_device_get_part_start_sector(struct uprov_device *device, const size_t part_index);

| Returns a given partitions start sector.

	.. list-table::
		:header-rows: 1

		* - Param
		  - Decription
		* - device
		  - | Pointer to a valid ``struct`` :c:struct:`uprov_device`.
		* - part_index
		  - | Must pass valid partition index value.

	Returns:
		| **on success:** Partition start sector
		| **on failure:** ``(uint64_t)-1`` or ``UINT64_MAX``

=========================================================================================================================================

================================
uprov_device_get_part_end_sector
================================

.. c:function:: uint64_t uprov_device_get_part_end_sector(struct uprov_device *device, const size_t part_index);

| Returns a given partitions end sector.

	.. list-table::
		:header-rows: 1

		* - Param
		  - Decription
		* - device
		  - | Pointer to a valid ``struct`` :c:struct:`uprov_device`.
		* - part_index
		  - | Must pass valid partition index value.

	Returns:
		| **on success:** Partition end sector
		| **on failure:** ``(uint64_t)-1`` or ``UINT64_MAX``

=========================================================================================================================================

=================================
uprov_device_get_part_size_sector
=================================

.. c:function:: uint64_t uprov_device_get_part_size_sector(struct uprov_device *device, const size_t part_index);

| Returns amount of sectors a partition has available.

	.. list-table::
		:header-rows: 1

		* - Param
		  - Decription
		* - device
		  - | Pointer to a valid ``struct`` :c:struct:`uprov_device`.
		* - part_index
		  - | Must pass valid partition index value.

	Returns:
		| **on success:** Partition sector count
		| **on failure:** ``(uint64_t)-1`` or ``UINT64_MAX``

=========================================================================================================================================

================================
uprov_device_get_part_size_bytes
================================

.. c:function:: uint64_t uprov_device_get_part_size_bytes(struct uprov_device *device, const size_t part_index);

| Returns amount of bytes a partition has available.

	.. list-table::
		:header-rows: 1

		* - Param
		  - Decription
		* - device
		  - | Pointer to a valid ``struct`` :c:struct:`uprov_device`.
		* - part_index
		  - | Must pass valid partition index value.

	Returns:
		| **on success:** Partition size in bytes
		| **on failure:** ``(uint64_t)-1`` or ``UINT64_MAX``

=========================================================================================================================================

====================================
uprov_device_get_part_size_kilobytes
====================================

.. c:function:: uint64_t uprov_device_get_part_size_kilobytes(struct uprov_device *device, const size_t part_index);

| Returns amount of kilobytes a partition has available.

	.. list-table::
		:header-rows: 1

		* - Param
		  - Decription
		* - device
		  - | Pointer to a valid ``struct`` :c:struct:`uprov_device`.
		* - part_index
		  - | Must pass valid partition index value.

	Returns:
		| **on success:** Partition size in kilobytes
		| **on failure:** ``(uint64_t)-1`` or ``UINT64_MAX``

=========================================================================================================================================

====================================
uprov_device_get_part_size_megabytes
====================================

.. c:function:: uint64_t uprov_device_get_part_size_megabytes(struct uprov_device *device, const size_t part_index);

| Returns amount of megabytes a partition has available.

	.. list-table::
		:header-rows: 1

		* - Param
		  - Decription
		* - device
		  - | Pointer to a valid ``struct`` :c:struct:`uprov_device`.
		* - part_index
		  - | Must pass valid partition index value.

	Returns:
		| **on success:** Partition size in megabytes
		| **on failure:** ``(uint64_t)-1`` or ``UINT64_MAX``

=========================================================================================================================================

====================================
uprov_device_get_part_size_gigabytes
====================================

.. c:function:: uint64_t uprov_device_get_part_size_gigabytes(struct uprov_device *device, const size_t part_index);

| Returns amount of gigabytes a partition has available.

	.. list-table::
		:header-rows: 1

		* - Param
		  - Decription
		* - device
		  - | Pointer to a valid ``struct`` :c:struct:`uprov_device`.
		* - part_index
		  - | Must pass valid partition index value.

	Returns:
		| **on success:** Partition size in gigabytes
		| **on failure:** ``(uint64_t)-1`` or ``UINT64_MAX``

=========================================================================================================================================

=============================
uprov_device_get_part_logical
=============================

.. c:function:: uint8_t uprov_device_get_part_logical(struct uprov_device *device, const size_t part_index);

| Returns a boolean value determining
| if the partition is logical or not.
|
| ``1`` if logical
| ``0`` if not logical
|
| Only set if disk is MBR.

	.. list-table::
		:header-rows: 1

		* - Param
		  - Decription
		* - device
		  - | Pointer to a valid ``struct`` :c:struct:`uprov_device`.
		* - part_index
		  - | Must pass valid partition index value.

	Returns:
		| **on success:** Boolean value ``1`` if logical partition ``0`` if not
		| **on failure:** ``(uint8_t)-1`` or ``UINT8_MAX``

=========================================================================================================================================

==============================
uprov_device_get_part_extended
==============================

.. c:function:: uint8_t uprov_device_get_part_extended(struct uprov_device *device, const size_t part_index);

| Returns a boolean value determining
| if the partition is extended or not.
|
| ``1`` if extended
| ``0`` if not extended
|
| Only set if disk is MBR.

	.. list-table::
		:header-rows: 1

		* - Param
		  - Decription
		* - device
		  - | Pointer to a valid ``struct`` :c:struct:`uprov_device`.
		* - part_index
		  - | Must pass valid partition index value.

	Returns:
		| **on success:** Boolean value ``1`` if logical partition ``0`` if not
		| **on failure:** ``(uint8_t)-1`` or ``UINT8_MAX``

=========================================================================================================================================

============================
uprov_device_get_part_fstype
============================

.. c:function:: const char *uprov_device_get_part_fstype(struct uprov_device *device, const size_t part_index);

| Returns the partitions file
| system type in string format.

	.. list-table::
		:header-rows: 1

		* - Param
		  - Decription
		* - device
		  - | Pointer to a valid ``struct`` :c:struct:`uprov_device`.
		* - part_index
		  - | Must pass valid partition index value.

	Returns:
		| **on success:** File system type in string format
		| **on failure:** ``NULL``

=========================================================================================================================================

=============================
uprov_device_get_part_fslabel
=============================

.. c:function:: const char *uprov_device_get_part_fslabel(struct uprov_device *device, const size_t part_index);

| Returns the partitions file
| system label in string format.

	.. list-table::
		:header-rows: 1

		* - Param
		  - Decription
		* - device
		  - | Pointer to a valid ``struct`` :c:struct:`uprov_device`.
		* - part_index
		  - | Must pass valid partition index value.

	Returns:
		| **on success:** File system label in string format
		| **on failure:** ``NULL``

=========================================================================================================================================

===============================
uprov_device_get_part_partlabel
===============================

.. c:function:: const char *uprov_device_get_part_partlabel(struct uprov_device *device, const size_t part_index);

| Returns the partitions **PARTLABEL**
| in string format. Only used if
| the disk is GPT.

	.. list-table::
		:header-rows: 1

		* - Param
		  - Decription
		* - device
		  - | Pointer to a valid ``struct`` :c:struct:`uprov_device`.
		* - part_index
		  - | Must pass valid partition index value.

	Returns:
		| **on success:** GPT PARTLABEL in string format
		| **on failure:** ``NULL``

=========================================================================================================================================

===============================
uprov_device_get_part_type_code
===============================

.. c:function:: uint32_t uprov_device_get_part_type_code(struct uprov_device *device, const size_t part_index);

| Returns type code given to a partition
| in unsigned integer format. Only used if
| the disk is MBR.

	.. list-table::
		:header-rows: 1

		* - Param
		  - Decription
		* - device
		  - | Pointer to a valid ``struct`` :c:struct:`uprov_device`.
		* - part_index
		  - | Must pass valid partition index value.

	Returns:
		| **on success:** Partition type code in integer format
		| **on failure:** ``(uint32_t)-1`` or ``UINT32_MAX``

=========================================================================================================================================

======================================
uprov_device_get_part_type_code_string
======================================

.. c:function:: const char *uprov_device_get_part_type_code_string(struct uprov_device *device, const size_t part_index);

| Returns the partitions type code
| in string format. Only used if
| the disk is GPT.

	.. list-table::
		:header-rows: 1

		* - Param
		  - Decription
		* - device
		  - | Pointer to a valid ``struct`` :c:struct:`uprov_device`.
		* - part_index
		  - | Must pass valid partition index value.

	Returns:
		| **on success:** Partition type code in string format
		| **on failure:** ``NULL``

=========================================================================================================================================

====================
uprov_device_destroy
====================

.. c:function:: void uprov_device_destroy(struct uprov_device *device);

| Frees any allocated memory and closes FD's (if open)
| created after :c:func:`uprov_device_create` call.

	.. list-table::
		:header-rows: 1

		* - Param
	          - Decription
		* - device
		  - | Pointer to a valid ``struct`` :c:struct:`uprov_device`.

=========================================================================================================================================

==========================
uprov_device_destroy_parts
==========================

.. c:function:: void uprov_device_destroy_parts(struct uprov_device *device);

| Zero's out memory storing data related
| to the current partition table.

	.. list-table::
		:header-rows: 1

		* - Param
	          - Decription
		* - device
		  - | Pointer to a valid ``struct`` :c:struct:`uprov_device`.

=========================================================================================================================================

=======================
uprov_device_get_sizeof
=======================

.. c:function:: int uprov_device_get_sizeof(void);

| Returns size of the internal structure. So,
| if caller decides to allocate memory outside
| of API interface they know the exact amount
| of bytes.

	Returns:
		| **on success:** sizeof(``struct`` :c:struct:`uprov_device`)
		| **on failure:** sizeof(``struct`` :c:struct:`uprov_device`)

=========================================================================================================================================

=========================
uprov_device_str_to_bytes
=========================

.. c:function:: size_t uprov_device_str_to_bytes(char *size);

| Returns size in bytes after
| converting caller passed string.

	.. list-table::
		:header-rows: 1

		* - Param
		  - Decription
		* - size
		  - | Must pass string to convert to bytes
		    |
		    | Accepted Formats:
		    |		<number>G - for gigabytes
		    |		<number>M - for megabytes
		    |		<number>K - for kilobytes
		    |		<number>  - for bytes

	Returns:
		| **on success:** String to byte conversion
		| **on failure:** ``(size_t)-1``

=========================================================================================================================================

.. _calloc(3): https://www.man7.org/linux/man-pages/man3/malloc.3.html
.. _free(3): https://www.man7.org/linux/man-pages/man3/free.3.html
.. _GPT_fdisk#Partition_type: https://wiki.archlinux.org/title/GPT_fdisk#Partition_type
.. _calloc(3): https://www.man7.org/linux/man-pages/man3/malloc.3.html
.. _free(3): https://www.man7.org/linux/man-pages/man3/free.3.html
.. _GPT_fdisk#Partition_type: https://wiki.archlinux.org/title/GPT_fdisk#Partition_type
.. _UDO_FILE_PATH_MAX: https://libudo.readthedocs.io/en/latest/macros.html#c.UDO_FILE_PATH_MAX
.. _enum fdisk_ask_type: https://github.com/util-linux/util-linux/blob/master/libfdisk/src/libfdisk.h.in
