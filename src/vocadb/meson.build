# Also used by songbot-export-json, so built without the scraper
json_lib = static_library('json_module', 'json.cppm',
    cpp_args: ['-DNLOHMANN_JSON_BUILD_MODULES'],
    dependencies: [std_dep, nlohmann_json_dep],
)

vocadb_api_lib = static_library('vocadb_api', 'vocadb-api.cppm',
    dependencies: [std_dep],
)

vocadb_songs_lib = static_library('vocadb_songs', 'gen/vocadb_songs.cppm',
    link_with: [vocadb_api_lib],
    dependencies: [std_dep],
    override_options: data_options,
)

# Shared, not static: these four modules carry ~88 MB of the binary's
# .rodata and none of them depends on the concerts data. As its own .so the
# container image can ship it in its own layer, which a concerts-only change
# leaves byte-identical.
vocadb_lib = shared_library('songbot-vocadb',
    'gen/release_events.cppm',
    'gen/localvoid_charts.cppm',
    link_whole: [vocadb_api_lib, vocadb_songs_lib],
    dependencies: [std_dep],
    override_options: data_options,
    install: true,
)

if get_option('build_anidb_sourcegen')

  curl_cpr_dep = dependency('cpr')
  # Without its compile args, as for prometheus_lib
  cpr_lib = static_library('cpr_module', 'cpr.cppm',
      cpp_header_units: ['<cpr/cpr.h>'],
      dependencies: [std_dep, curl_cpr_dep.partial_dependency(includes: true, links: true, link_args: true)],
  )

  magic_dep = dependency('libmagic')
  magic_lib = static_library('magic_module', 'magic.cppm',
      link_with: [data_lib],
      dependencies: [std_dep, magic_dep],
  )

  scraper_conf_data = configuration_data()
  scraper_conf_data.set('RES_DIR', meson.project_source_root() / 'res/')
  scraper_conf_data.set('GEN_DIR', meson.current_source_dir() / 'gen/')
  scraper_conf_file = configure_file(input: 'config.h.in',
                                     output: 'config.h',
                                     configuration: scraper_conf_data)

  scraper_src = ['main.cpp', 'scraper.cpp']

  scraper_exe = executable('vocadb-scraper', scraper_src,
                           dependencies: [std_dep],
                           link_with: [concerts_lib, json_lib, cpr_lib, magic_lib, vocadb_api_lib],
                           sources: scraper_conf_file)

endif
