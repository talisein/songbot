ut_lib = static_library('ut', 'ut.cppm',
    dependencies: [std_dep, boostut_dep],
)

ut_args = ['-r', 'junit', '-o']
songs_test =  executable('songs_test', 'songs.cpp',
                         link_with: [ut_lib, markup_lib],
                         dependencies: [std_dep],
                         install: get_option('install_tests'))
test('songs', songs_test, args: [ut_args])

concerts_test =  executable('concerts_test', 'concerts.cpp',
                            link_with: [ut_lib, concerts_lib],
                            dependencies: [std_dep],
                            install: get_option('install_tests'))
test('concerts', concerts_test, args: [ut_args])

project_diva_test = executable('project_diva_test', 'project_diva.cpp',
                               link_with: [ut_lib, data_lib],
                               dependencies: [std_dep],
                               install: get_option('install_tests'))
test('project_diva', project_diva_test, args: [ut_args])

export_json_test = executable('export_json_test', ['export_json.cpp', '../src/export_json.cpp'],
                              link_with: [ut_lib, concerts_lib, json_lib, vocadb_songs_lib],
                              dependencies: [std_dep],
                              include_directories: include_directories('../src'),
                              install: get_option('install_tests'))
test('export_json', export_json_test, args: [ut_args])

netstat_test = executable('netstat_test', ['netstat.cpp', '../src/netstat.cpp'],
                          link_with: [ut_lib],
                          dependencies: [std_dep],
                          include_directories: include_directories('../src'),
                          install: get_option('install_tests'))
test('netstat', netstat_test, args: [ut_args])

benchmark_exe = executable('lookup_benchmark', 'benchmark.cpp',
                           link_with: [concerts_lib],
                           dependencies: [std_dep],
                           install: get_option('install_tests'))
benchmark('lookup_performance', benchmark_exe)
