project('songbot', ['c', 'cpp'],
        license : 'GPLv3+',
        version : '0.0.1',
        # C++ modules: meson-with-modules from git.miku/rpms, not Fedora's
        # meson, which rejects cpp_header_units and has no dependency('std').
        meson_version : '>=1.12.0',
        default_options : ['c_std=c23',
                           'cpp_std=c++26',
                           'buildtype=release',
                           'werror=true',
                           'optimization=g'])


# The magic_enum-devel package from git.miku/rpms/magic_enum. Fedora's is too old
# and has no module interface, which src/meson.build compiles with songbot's
# flags.
magic_enum_dep = dependency('magic_enum', version: '>=0.10.0')
magic_enum_module_src = files(magic_enum_dep.get_variable('prefix') / 'share' / 'magic_enum' / 'magic_enum.cppm')

# From git.miku/rpms/uni-algo, header-only
uni_algo_dep = dependency('uni-algo', version: '>=1.2.0')

# ut-devel from git.miku/rpms/ut. It has only CMake files, and they add a define,
# which partial_dependency leaves out: see "MODULE FLAGS" below.
boostut_dep = dependency('ut', version: '>=2.3.1', method: 'cmake',
                         modules: ['Boost::ut']).partial_dependency(includes: true)

systemd_dep = dependency('libsystemd')

zlib_dep = dependency('zlib')
ssl_dep = dependency('openssl')

# D++ and its module interface, which src/meson.build compiles with songbot's
# flags. The dpp-static package from git.miku/rpms/dpp, a static library with
# songbot's patches.
dpp_dep = dependency('dpp', version: '>=10.1.7')
dpp_module_src = files(dpp_dep.get_variable('includedir') / 'dpp' / 'dpp.cppm')
nlohmann_json_dep = dependency('nlohmann_json', fallback: ['json', 'nlohmann_json_multiple_headers'])

# From git.miku/rpms/prometheus-cpp, shared: songbot-runtime has it too
prometheus_core_dep = dependency('prometheus-cpp-core')
prometheus_pull_dep = dependency('prometheus-cpp-pull')
prometheus_dep = declare_dependency(dependencies: [prometheus_pull_dep, prometheus_core_dep, zlib_dep])

# sqlite_orm-devel from git.miku/rpms/sqlite_orm, header-only, with a patch that
# its module interface needs to work with -freflection. AGPL: once the bot links
# it, Discord users must be offered the source.
if get_option('settings_store')
  sqlite_orm_dep = dependency('sqlite_orm', version: '>=1.10')
  sqlite_orm_module_src = files(sqlite_orm_dep.get_variable('moduledir') / 'sqlite_orm.cxx')
endif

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
