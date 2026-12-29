# MODULE LIBRARIES. A target that imports a module links the library that holds
# its .cppm; Meson scans the sources and works out the order. What decides which
# modules share a library is who can do without them:
#   - a source that fails to scan stops its whole target, so concerts, which
#     Containerfile's first stage stubs out, is apart from the rest of the data
#   - the JSON exporter and the tests don't need dpp or prometheus

# Third-party libraries as modules
uni_algo_lib = static_library('uni_algo', 'uni_algo.cppm',
    cpp_header_units: ['uni_algo/all.h'],
    dependencies: [std_dep, uni_algo_dep],
)

magic_enum_lib = static_library('magic_enum', magic_enum_module_src,
    cpp_args: ['-DMAGIC_ENUM_USE_STD_MODULE'],
    dependencies: [std_dep, magic_enum_dep],
)

# Without prometheus_dep's compile args: zlib's -DWITH_GZFILEOP would make this
# target's header units differ from its importers' (see "MODULE FLAGS" in the
# root meson.build), and the module would be compiled a second time for them.
prometheus_lib = static_library('prometheus_module', 'prometheus.cppm',
    cpp_header_units: ['prometheus/registry.h', 'prometheus/exposer.h', 'prometheus/histogram.h'],
    dependencies: [std_dep, prometheus_dep.partial_dependency(includes: true, links: true, link_args: true)],
)

dpp_module_lib = static_library('dpp_module', dpp_module_src,
    dependencies: [std_dep, dpp_dep, nlohmann_json_dep],
)

# For the libraries of constexpr data. -Wall makes GCC evaluate the initializers
# again: it took half as much memory again to compile concerts-frequencies.cpp,
# which is already the most expensive source here (7 GB and up).
data_options = ['warning_level=0']

errors_lib = static_library('errors', 'errors.cppm',
    dependencies: [std_dep],
)

# Songs and games. They share a library because the check on the DIVA tracks
# needs songs.table, which is private so that nothing else can import it.
data_lib = static_library('data',
    'text.cppm',
    'text.cpp',
    'tables.cppm',
    'songs.cppm',
    'songs-table.cppm',
    'songs-lookup.cpp',
    'songs-search.cpp',
    'games.cppm',
    'games-diva.cpp',
    'games-sekai.cpp',
    cpp_private_module_interfaces: ['songs-table.cppm'],
    link_with: [errors_lib, uni_algo_lib, magic_enum_lib],
    dependencies: [std_dep],
    override_options: data_options,
)

# Apart from data_lib because only what talks to Discord needs it
markup_lib = static_library('markup', 'markup.cppm', 'markup.cpp',
    link_with: [data_lib],
    dependencies: [std_dep],
)

costumes_lib = static_library('costumes', 'costumes.cppm', 'costumes-table.cpp',
    link_with: [data_lib],
    dependencies: [std_dep],
)

# Shared for the same reason as vocadb_lib: 19 MB of pictures that seldom change
costume_picture_data_lib = shared_library('songbot-costumes',
    'costumes-picture-data.cppm',
    'gen/costume_pictures.cpp',
    dependencies: [std_dep],
    override_options: data_options,
    install: true,
)

costume_pictures_lib = static_library('costume_pictures',
    'costumes-pictures.cppm',
    'costumes-pictures.cpp',
    link_with: [costumes_lib, costume_picture_data_lib],
    dependencies: [std_dep],
)

concerts_lib = static_library('concerts',
    'concerts.cppm',
    'concerts-setlists.cpp',
    'concerts-lookup.cpp',
    'concerts-frequencies.cpp',
    'concerts-schedule.cpp',
    'concerts-shows.cpp',
    'concerts-stats.cpp',
    'concerts-costumes.cpp',
    cpp_internal_partitions: ['concerts-setlists.cpp'],
    link_with: [data_lib, costumes_lib],
    dependencies: [std_dep],
    override_options: data_options,
)

netstat_lib = static_library('netstat', 'netstat.cppm', 'netstat.cpp',
    dependencies: [std_dep],
)

systemd_lib = static_library('systemd_module', 'systemd.cppm', 'systemd.cpp',
    dependencies: [std_dep, systemd_dep],
)

config_lib = static_library('config', 'config.cppm', 'config.cpp',
    dependencies: [std_dep],
)

# Also used by songbot-export-json, so built without the scraper
json_lib = static_library('json_module', 'json.cppm',
    cpp_args: ['-DNLOHMANN_JSON_BUILD_MODULES'],
    dependencies: [std_dep, nlohmann_json_dep],
)

posts_lib = static_library('posts', 'posts.cppm', 'posts.cpp',
    link_with: [json_lib],
    dependencies: [std_dep],
)

guild_settings_lib = static_library('guild_settings', 'guild_settings.cppm',
    dependencies: [std_dep],
)

# THE SETTINGS STORE: see docs/settings-store.md

# Knows neither D++ nor SQLite
db_worker_lib = static_library('db_worker', 'async.cppm', 'db_worker.cppm',
    dependencies: [std_dep],
)

# sqlite_orm is private, so that nothing but settings_db.cpp can import it
settings_db_lib = static_library('settings_db', 'settings_db.cppm', 'settings_db.cpp', sqlite_orm_module_src,
    cpp_private_module_interfaces: [sqlite_orm_module_src],
    link_with: [posts_lib],
    dependencies: [std_dep, sqlite_orm_dep],
)

settings_lib = static_library('settings', 'dpp_sender.cppm', 'settings.cppm', 'settings.cpp',
    link_with: [db_worker_lib, settings_db_lib, errors_lib, dpp_module_lib],
    dependencies: [std_dep],
)

# Doesn't know D++, for its test
db_metrics_lib = static_library('db_metrics', 'db_metrics.cppm', 'db_metrics.cpp',
    link_with: [db_worker_lib, settings_db_lib, prometheus_lib],
    dependencies: [std_dep],
)

bot_lib = static_library('bot',
    'bot.cppm',
    'bot-command.cpp',
    'bot-context.cpp',
    link_with: [concerts_lib, dpp_module_lib, prometheus_lib, config_lib, netstat_lib, systemd_lib, settings_lib,
                db_metrics_lib, guild_settings_lib],
    dependencies: [std_dep],
)

reconcile_sekai = executable('reconcile_sekai', 'reconcile_sekai.cpp',
    link_with: [markup_lib],
    dependencies: [std_dep],
    link_args: ['-lstdc++exp'],
)

python3 = find_program('python3')
project_version = custom_target('version.hpp',
    input: 'version.hpp.in',
    output: 'version.hpp',
    command: [python3, files('gen_version.py'), '@INPUT@', '@OUTPUT@', meson.project_version()],
    build_always_stale: true,
)

vocadb_interface_lib = static_library('vocadb_interface', 'vocadb.cppm', 'localvoid.cppm',
    dependencies: [std_dep],
)

vocadb_songs_lib = static_library('vocadb_songs', 'gen/vocadb_songs.cpp',
    link_with: [vocadb_interface_lib],
    dependencies: [std_dep],
    override_options: data_options,
)

# Shared, not static: the data is ~88 MB of .rodata and none of it depends on
# the concerts. As its own .so the container image can ship it in its own layer,
# which stays byte-identical unless the data changes. So no other code goes in.
vocadb_lib = shared_library('songbot-vocadb',
    'gen/release_events.cpp',
    'gen/localvoid_charts.cpp',
    link_whole: [vocadb_interface_lib, vocadb_songs_lib],
    dependencies: [std_dep],
    override_options: data_options,
    install: true,
)

vocadb_queries_lib = static_library('vocadb_queries',
    'vocadb-queries.cppm',
    'vocadb-queries.cpp',
    'localvoid.cpp',
    link_with: [data_lib, vocadb_interface_lib],
    dependencies: [std_dep],
)

# Only the part of the vocadb data songs.json needs (publish_date), not all of
# vocadb_lib: publish-data CI then skips the release_events and localvoid
# compiles.
export_json_exe = executable('songbot-export-json', ['export_json_main.cpp', 'export_json.cpp'],
    link_with: [concerts_lib, costume_pictures_lib, vocadb_songs_lib, json_lib],
    dependencies: [std_dep],
    link_args: ['-lstdc++exp'],
)

commands_lib = static_library('commands',
    'commands.cppm',
    'commands.cpp',
    # Declarations several commands share. The file without the prefix, if
    # any, defines them.
    'commands-factories.cpp',
    'commands-history.cpp',
    'commands-setlist_message.cpp',
    'commands-song_card.cpp',
    'history.cpp',
    'setlist_message.cpp',
    'song_card.cpp',
    'attended_command.cpp',
    'config_command.cpp',
    'erase_command.cpp',
    'freq_command.cpp',
    'freqtour_command.cpp',
    'last_command.cpp',
    'lastp_command.cpp',
    'lvchart_command.cpp',
    'module_command.cpp',
    'mydebuts_command.cpp',
    'mylast_command.cpp',
    'mymisses_command.cpp',
    'mystats_command.cpp',
    'nextlive_command.cpp',
    'producer_command.cpp',
    'setlist_command.cpp',
    'song_command.cpp',
    cpp_internal_partitions: [
        'commands-factories.cpp',
        'commands-history.cpp',
        'commands-setlist_message.cpp',
        'commands-song_card.cpp',
    ],
    link_with: [concerts_lib, costume_pictures_lib, markup_lib, bot_lib, vocadb_queries_lib],
    dependencies: [std_dep],
)

exe = executable('songbot', 'main.cpp',
                 dependencies: [std_dep],
                 install: true,
                 sources: project_version,
                 link_with: [commands_lib, vocadb_lib],
                 link_args: ['-lstdc++exp'],
                 export_dynamic: true
                )

# The scraper that writes gen/
if get_option('build_anidb_sourcegen')

  curl_cpr_dep = dependency('cpr')
  # Without its compile args, as for prometheus_lib
  cpr_lib = static_library('cpr_module', 'cpr.cppm',
      cpp_header_units: ['<cpr/cpr.h>'],
      dependencies: [std_dep, curl_cpr_dep.partial_dependency(includes: true, links: true, link_args: true)],
  )

  magic_dep = dependency('libmagic')
  magic_lib = static_library('magic_module', 'magic.cppm',
      dependencies: [std_dep, magic_dep],
  )

  scraper_conf_data = configuration_data()
  scraper_conf_data.set('RES_DIR', meson.project_source_root() / 'res/')
  scraper_conf_data.set('GEN_DIR', meson.current_source_dir() / 'gen/')
  scraper_conf_file = configure_file(input: 'config.h.in',
                                     output: 'config.h',
                                     configuration: scraper_conf_data)

  scraper_src = ['scraper_main.cpp', 'scraper.cpp']

  scraper_exe = executable('vocadb-scraper', scraper_src,
                           dependencies: [std_dep],
                           link_with: [concerts_lib, json_lib, cpr_lib, magic_lib, vocadb_queries_lib],
                           sources: scraper_conf_file)

endif
