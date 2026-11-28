tests_dir = meson.current_source_dir()

libcmocka = dependency('cmocka', required: true)

progs = [
  'test-device.c',
  'test-version.c',
  'test-cmdline.c',
]

original_args = pargs
foreach p : progs
  exec_name = p.substring(0,-2) # remove .c extension from name

  test_exec_fs = files(p)

  if p == 'test-cmdline.c'
    test_exec_fs += cmdline_src
  endif

  if p == 'test-device.c'
    pargs += [
      '-DMBR_DISK_CONFIG="@0@/mbr-disk.txt"'.format(tests_dir),
      '-DGPT_DISK_CONFIG="@0@/gpt-disk.txt"'.format(tests_dir)
    ]
  endif

  exec = executable(exec_name,
                    test_exec_fs,
                    link_with: libuprov,
                    dependencies: [libcmocka, libudo],
                    include_directories: [inc],
                    c_args: pargs,
                    install: false)

  test(exec_name, exec)
  pargs = original_args
endforeach
