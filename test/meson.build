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

costumes_test = executable('costumes_test', 'costumes.cpp',
                           link_with: [ut_lib, costume_pictures_lib],
                           dependencies: [std_dep],
                           install: get_option('install_tests'))
test('costumes', costumes_test, args: [ut_args])

project_diva_test = executable('project_diva_test', 'project_diva.cpp',
                               link_with: [ut_lib, data_lib],
                               dependencies: [std_dep],
                               install: get_option('install_tests'))
test('project_diva', project_diva_test, args: [ut_args])

export_json_test = executable('export_json_test', ['export_json.cpp', '../src/export_json.cpp'],
                              link_with: [ut_lib, concerts_lib, costume_pictures_lib, json_lib, vocadb_songs_lib],
                              dependencies: [std_dep],
                              include_directories: include_directories('../src'),
                              install: get_option('install_tests'))
test('export_json', export_json_test, args: [ut_args])

netstat_test = executable('netstat_test', 'netstat.cpp',
                          link_with: [ut_lib, netstat_lib],
                          dependencies: [std_dep],
                          install: get_option('install_tests'))
test('netstat', netstat_test, args: [ut_args])

benchmark_exe = executable('lookup_benchmark', 'benchmark.cpp',
                           link_with: [concerts_lib],
                           dependencies: [std_dep],
                           install: get_option('install_tests'))
benchmark('lookup_performance', benchmark_exe)

temp_dir_lib = static_library('temp_dir', 'temp_dir.cppm',
    dependencies: [std_dep],
)

# Not a test: prints what a command would answer
executable('preview_commands', 'preview_commands.cpp',
           link_with: [commands_lib, vocadb_lib, temp_dir_lib],
           dependencies: [std_dep],
           link_args: ['-lstdc++exp'])

db_worker_test = executable('db_worker_test', 'db_worker.cpp',
                            link_with: [ut_lib, db_worker_lib],
                            dependencies: [std_dep],
                            install: get_option('install_tests'))
test('db_worker', db_worker_test, args: [ut_args])

# stdexec-devel has no pkg-config file, but it is only headers
db_worker_stdexec_test = executable('db_worker_stdexec_test', 'db_worker_stdexec.cpp',
                                    dependencies: [std_dep],
                                    install: get_option('install_tests'))
test('db_worker_stdexec', db_worker_stdexec_test)

settings_db_test = executable('settings_db_test', 'settings_db.cpp',
                              link_with: [ut_lib, settings_db_lib, temp_dir_lib],
                              dependencies: [std_dep, dependency('sqlite3')],
                              link_args: ['-lstdc++exp'],
                              install: get_option('install_tests'))
test('settings_db', settings_db_test, args: [ut_args])

settings_test = executable('settings_test', 'settings.cpp',
                           link_with: [ut_lib, settings_lib, temp_dir_lib],
                           dependencies: [std_dep],
                           link_args: ['-lstdc++exp'],
                           install: get_option('install_tests'))
test('settings', settings_test, args: [ut_args])

db_metrics_test = executable('db_metrics_test', 'db_metrics.cpp',
                             link_with: [ut_lib, db_metrics_lib, temp_dir_lib],
                             dependencies: [std_dep],
                             link_args: ['-lstdc++exp'],
                             install: get_option('install_tests'))
test('db_metrics', db_metrics_test, args: [ut_args])

posts_test = executable('posts_test', 'posts.cpp',
                        link_with: [ut_lib, posts_lib],
                        dependencies: [std_dep],
                        install: get_option('install_tests'))
test('posts', posts_test, args: [ut_args])

config_test = executable('config_test', 'config.cpp',
                         link_with: [ut_lib, config_lib, temp_dir_lib],
                         dependencies: [std_dep],
                         install: get_option('install_tests'))
test('config', config_test, args: [ut_args])

guild_settings_test = executable('guild_settings_test', 'guild_settings.cpp',
                                 link_with: [ut_lib, guild_settings_lib],
                                 dependencies: [std_dep],
                                 install: get_option('install_tests'))
test('guild_settings', guild_settings_test, args: [ut_args])
