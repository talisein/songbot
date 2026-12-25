project('songbot', ['c', 'cpp'],
        license : 'GPLv3+',
        version : '0.0.1',
        # C++ modules: meson-with-modules from git.miku/rpms, not Fedora's
        # meson, which rejects cpp_header_units and has no dependency('std').
        meson_version : '>=1.12.0',
        default_options : ['c_std=c23',
                           'cpp_std=c++26',
                           'buildtype=release',
                           'optimization=g'])


# Always the wrap, never a system package: src/meson.build compiles upstream's
# module/magic_enum.cppm, which header-only packages don't install.
magic_enum_proj = subproject('magic_enum', version: '>=0.10.0')
magic_enum_dep = magic_enum_proj.get_variable('magic_enum_dep')
magic_enum_module_src = magic_enum_proj.get_variable('magic_enum_module_src')

uni_algo_dep = dependency('uni-algo',
                          fallback: ['uni-algo'])

boostut_dep = dependency('ut',
                         default_options: {'wrap_mode': 'forcefallback'},
                         fallback: ['boostut', 'boostut_dep'])

systemd_dep = dependency('libsystemd')

zlib_dep = dependency('zlib')
ssl_dep = dependency('openssl')

# PREBUILT IN songbot-sdk: D++ and prometheus-cpp. sdk-update.yml builds each
# overlay standalone (tools/sdk-install-subproject.sh) and installs it with
# .pc files, so CI does not compile them on every run. An SDK copy is used
# only when it was built from exactly this checkout's wrap and overlay: its .pc
# carries `srchash`, from tools/srchash.sh, and it is compared here with the
# same script's output. A version check would not do -- renovate bumps a wrap
# without the overlay's hand-written project() version, and an overlay-only
# change (a new .cpp) keeps the version -- and either way the PR must compile
# the overlay, which is what pr-build.yml is for. Any mismatch, or no SDK copy
# at all, builds the wrap as before.
#
# Probed with pkg-config directly rather than dependency(required: false), so
# the fallback path never resolves the system copy before the subproject's own
# meson.override_dependency().
pkgconf_prog = find_program('pkg-config', 'pkgconf', required: false)
sdk_prebuilt = {}
foreach wrap, pc : {'dpp': 'dpp', 'prometheus-cpp': 'prometheus-cpp-core'}
  want = run_command('tools/srchash.sh', wrap, check: true).stdout().strip()
  have = ''
  if pkgconf_prog.found()
    have = run_command(pkgconf_prog, '--variable=srchash', pc,
                       check: false).stdout().strip()
  endif
  if have != '' and have != want
    warning('The installed @0@ (@1@.pc) was built from a different @0@.wrap or overlay; building it from the wrap instead'.format(wrap, pc))
  endif
  sdk_prebuilt += {wrap: have == want}
endforeach

# DPP discord library — native Meson build via subprojects/packagefiles/dpp/meson.build
# and its module interface, which src/meson.build compiles with songbot's flags
if sdk_prebuilt['dpp']
  dpp_dep = dependency('dpp')
  dpp_module_src = files(dpp_dep.get_variable('includedir') / 'dpp' / 'dpp.cppm')
else
  dpp_proj = subproject('dpp')
  dpp_dep = dpp_proj.get_variable('dpp_dep')
  dpp_module_src = dpp_proj.get_variable('dpp_module_src')
endif
nlohmann_json_dep = dependency('nlohmann_json', fallback: ['json', 'nlohmann_json_multiple_headers'])

# prometheus-cpp — native Meson build via subprojects/packagefiles/prometheus-cpp/meson.build
if sdk_prebuilt['prometheus-cpp']
  prometheus_core_dep = dependency('prometheus-cpp-core')
  prometheus_pull_dep = dependency('prometheus-cpp-pull')
else
  prometheus_proj = subproject('prometheus-cpp')
  prometheus_core_dep = prometheus_proj.get_variable('core_dep')
  prometheus_pull_dep = prometheus_proj.get_variable('pull_dep')
endif
prometheus_dep = declare_dependency(dependencies: [prometheus_pull_dep, prometheus_core_dep, zlib_dep])

# MODULE FLAGS BELONG HERE, NOT ON A TARGET. Meson compiles a module interface
# again for every distinct set of language flags among the targets importing it,
# and the song and concert data is slow to compile. uni_algo and prometheus are
# built on header units, so for them and everything that imports them (util,
# songs, concerts, ...) a -D that only some targets have counts as well.
#
# -freflection turns on C++26 static reflection, which magic_enum >= 0.10 uses in
# place of its __PRETTY_FUNCTION__ parsing; std is built with it too, so that
# `import std` provides <meta>. MAGIC_ENUM_REQUIRE_STD_REFLECTION makes any TU
# that preprocesses magic_enum (today only the module) fail rather than fall
# back to the old backend. The constexpr limits are for the generated data.
add_project_arguments( '-freflection',
                       '-DMAGIC_ENUM_REQUIRE_STD_REFLECTION',
                       '-fconstexpr-ops-limit=3355443200',
                       '-fconstexpr-loop-limit=2000000',
                       '--embed-dir=@0@'.format(meson.project_source_root() / 'res'),
                       '-DDPP_USE_EXTERNAL_JSON',
                       '-DUNI_ALGO_STATIC_DATA',
                       language: ['cpp'])

# `import std`. After add_project_arguments, because this declares the target
# that builds it. Every target takes it, which also gives them all the same
# -pthread.
std_dep = dependency('std')

subdir('src')
subdir('test')
