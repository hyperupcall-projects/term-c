project('termc', 'c',
  version: '0.1.0',
  license: 'MPL-2.0',
  meson_version: '>=0.55.0',
  default_options: ['c_std=c99', 'warning_level=2', 'default_library=static'])

inc = include_directories('include')
build_args = ['-DTERMC_BUILDING']
use_args = []
if get_option('default_library') == 'shared'
  use_args += '-DTERMC_SHARED'
endif

termc_lib = library('termc',
  'src/ansi.c', 'src/detect.c', 'src/regex.c', 'src/slice.c',
  'src/style.c', 'src/unicode.c', 'src/util.c', 'src/wrap.c',
  include_directories: inc,
  c_args: build_args + use_args,
  gnu_symbol_visibility: 'hidden',
  version: meson.project_version(),
  soversion: '0.1',
  install: true)

termc_dep = declare_dependency(
  link_with: termc_lib,
  include_directories: inc,
  compile_args: use_args,
  version: meson.project_version())
meson.override_dependency('termc', termc_dep)

install_headers('include/termc.h')
import('pkgconfig').generate(termc_lib,
  name: 'termc',
  description: 'Terminal string styling, measuring, slicing and wrapping',
  url: 'https://github.com/hyperupcall-projects/term-c',
  extra_cflags: use_args)

if not get_option('cli').disabled() and (get_option('cli').enabled() or not meson.is_subproject())
  executable('strip-ansi', 'cli/strip-ansi.c', dependencies: termc_dep, install: true)
endif

if not get_option('tests').disabled() and (get_option('tests').enabled() or not meson.is_subproject())
  cases = files('tests/parity/cases.txt')
  test('unit', executable('test_termc', 'tests/test_termc.c', dependencies: termc_dep))
  test('parity', executable('test_parity', 'tests/test_parity.c', dependencies: termc_dep), args: cases)
  if meson.get_compiler('c').has_header('regex.h')
    test_regex = executable('test_regex', 'tests/test_regex.c', dependencies: termc_dep)
    test('regex', test_regex, args: cases)
    test('regex-utf8', test_regex, args: [cases, 'C.UTF-8'])
  endif
endif
