ut_module = custom_target('ut_module',
    input: 'ut.cppm',
    output: ['ut.o', 'ut.gcm'],
    command: [
        cxx_compiler.cmd_array(),
        cpp26_args,
        '-fmodules',
        '-fmodule-mapper=@0@'.format(module_mapper_file.full_path()),
        '-c', '@INPUT@',
        '-o', '@OUTPUT0@',
        '-I', boostut_dep.get_variable('includedir', default_value: '@0@/subprojects/ut-v2.3.1/include/boost'.format(meson.project_source_root())),
        '-I', meson.current_source_dir(),
    ],
    depends: [std_module]
)

ut_args = ['-r', 'junit', '-o']
songs_test =  executable('songs_test', 'songs.cpp', ut_module, data_modules_gcm, vocadb_gcm,
                         link_whole: [data_modules_lib],
                         link_with: [vocadb_lib],
                         dependencies: [boostut_dep],
                         install: get_option('install_tests'))
test('songs', songs_test, args: [ut_args])

concerts_test =  executable('concerts_test', 'concerts.cpp', ut_module, data_modules_gcm, vocadb_gcm,
                            link_whole: [data_modules_lib],
                            link_with: [vocadb_lib],
                            dependencies: [boostut_dep],
                            install: get_option('install_tests'))
test('concerts', concerts_test, args: [ut_args])

project_diva_test = executable('project_diva_test', 'project_diva.cpp', ut_module, data_modules_gcm, vocadb_gcm,
                               link_whole: [data_modules_lib],
                               link_with: [vocadb_lib],
                               dependencies: [boostut_dep],
                               install: get_option('install_tests'))
test('project_diva', project_diva_test, args: [ut_args])

export_json_test = executable('export_json_test', ['export_json.cpp', '../src/export_json.cpp'], ut_module, data_modules_gcm, json_module, vocadb_gcm,
                              link_whole: [data_modules_lib],
                              link_with: [vocadb_lib],
                              dependencies: [boostut_dep],
                              include_directories: include_directories('../src'),
                              install: get_option('install_tests'))
test('export_json', export_json_test, args: [ut_args])

netstat_test = executable('netstat_test', ['netstat.cpp', '../src/netstat.cpp'], ut_module,
                          dependencies: [boostut_dep],
                          include_directories: include_directories('../src'),
                          install: get_option('install_tests'))
test('netstat', netstat_test, args: [ut_args])

benchmark_exe = executable('lookup_benchmark', 'benchmark.cpp', data_modules_gcm, vocadb_gcm,
                           link_whole: [data_modules_lib],
                           link_with: [vocadb_lib],
                           install: get_option('install_tests'))
benchmark('lookup_performance', benchmark_exe)
