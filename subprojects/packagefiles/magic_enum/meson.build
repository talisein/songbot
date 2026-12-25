# In place of upstream's meson.build, for magic_enum_module_src: songbot compiles
# module/magic_enum.cppm itself, with its own flags, and may not name a file
# inside a subproject except through a variable like this. Nothing is installed.
project('magic_enum', 'cpp', version: '0.10.0')

magic_enum_module_src = files('module/magic_enum.cppm')

magic_enum_dep = declare_dependency(
  include_directories: include_directories('include'),
  version: meson.project_version(),
)

meson.override_dependency('magic_enum', magic_enum_dep)
