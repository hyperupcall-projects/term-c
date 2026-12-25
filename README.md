# termc

Style, measure, slice and wrap terminal text in C and C++. termc is a C99
library without dependencies that does what these JavaScript packages do:

| JavaScript | termc |
| --- | --- |
| [ansi-styles](https://github.com/chalk/ansi-styles) | `TERMC_SGR_*`, `termc_style_*`, `termc_color_*`, `termc_rgb_to_*` |
| [has-ansi](https://github.com/chalk/has-ansi) | `termc_has_ansi`, `termc_ansi_find`, `termc_ansi_match` |
| [strip-ansi](https://github.com/chalk/strip-ansi) | `termc_strip_ansi`, `termc_strip_ansi_inplace`, `termc_stripper_*` |
| [strip-ansi-cli](https://github.com/chalk/strip-ansi-cli) | the `strip-ansi` program |
| [slice-ansi](https://github.com/chalk/slice-ansi) | `termc_slice_ansi` |
| [wrap-ansi](https://github.com/chalk/wrap-ansi) | `termc_wrap_ansi` |
| [string-width](https://github.com/sindresorhus/string-width) | `termc_string_width` |
| [supports-color](https://github.com/chalk/supports-color) | `termc_supports_color` |
| [supports-hyperlinks](https://github.com/chalk/supports-hyperlinks) | `termc_supports_hyperlinks` |
| [emoji-regex](https://github.com/mathiasbynens/emoji-regex) | `termc_emoji_find`, `termc_regex(TERMC_REGEX_EMOJI, …)` |
| control characters | `termc_control_find`, `termc_strip_control`, `termc_regex(TERMC_REGEX_CONTROL, …)` |

```c
#include <stdio.h>
#include <termc.h>

int main(void) {
    puts(TERMC_SGR_BOLD TERMC_SGR_RED "error:" TERMC_SGR_RESET " something broke");

    const char *text = TERMC_SGR_GREEN "Hello, 世界! 👩‍🚀" TERMC_SGR_FG_OFF;
    printf("%zu columns\n", termc_string_width(text, TERMC_NTS, 0)); /* 15 columns */

    char *part = termc_slice_ansi(text, TERMC_NTS, 7, 11, NULL);
    puts(part); /* 世界, still green */
    termc_free(part);
}
```

Everything is documented in [`include/termc.h`](include/termc.h), and
[`examples/demo.c`](examples/demo.c) is a longer example. Strings are UTF-8.
Pass their length in bytes, or `TERMC_NTS` if they are NUL-terminated. Free
returned strings with `termc_free()`.

## With `<regex.h>`

`termc_regex()` returns patterns for the regular expressions built into the C
library. They find exactly what the native functions find:

```c
#include <regex.h>
#include <termc.h>

regex_t re;
regmatch_t match;
regcomp(&re, termc_regex(TERMC_REGEX_ANSI, TERMC_REGEX_CURRENT), REG_EXTENDED);
if (regexec(&re, "a \033[31mred\033[39m word", 1, &match, 0) == 0) {
    /* match.rm_so is 2, match.rm_eo is 7 */
}
regfree(&re);
```

- `regcomp()` depends on the locale, so there are two versions of each pattern.
  `TERMC_REGEX_CURRENT` picks one for the current locale. If you call
  `setlocale()`, do it first.
- Only use group 0, the whole match. POSIX has no non-capturing groups, so the
  patterns contain others.
- `regexec()` stops at a NUL byte. The native functions do not, and are faster.
- Windows has no `<regex.h>`, but the patterns work with ports of it.

## Terminal capabilities

```c
if (termc_supports_color(stdout) >= TERMC_COLOR_256) { … }
if (termc_supports_hyperlinks(stdout)) {
    puts("\033]8;;https://example.com\033\\link\033]8;;\033\\");
}
```

The JavaScript packages also look for flags like `--no-color` on the command
line. A C library cannot see it, so pass it to `termc_supports_color_ex()` if
you want that. As in supports-color, `FORCE_COLOR=0` turns color off, but
`NO_COLOR` is not consulted.

## Install

The library is called `termc` everywhere. termc 0.1.0 is **not in any package
registry yet**; until it is, use the options that work from a Git repository or
a local copy.

<details open>
<summary><b>CMake</b>: FetchContent, CPM, or installed</summary>

```cmake
include(FetchContent)
FetchContent_Declare(termc
  GIT_REPOSITORY https://github.com/hyperupcall-projects/term-c.git
  GIT_TAG v0.1.0)
FetchContent_MakeAvailable(termc)

# or: CPMAddPackage("gh:hyperupcall-projects/term-c@0.1.0")
# or, after `cmake --install`: find_package(termc 0.1 CONFIG REQUIRED)

target_link_libraries(app PRIVATE termc::termc)
```
</details>

<details>
<summary><b>make</b> and <b>pkg-config</b></summary>

```sh
make && make check && sudo make install   # PREFIX=/usr/local
cc app.c $(pkg-config --cflags --libs termc)
```
</details>

<details>
<summary><b>Meson</b></summary>

`subprojects/termc.wrap`:

```ini
[wrap-git]
url = https://github.com/hyperupcall-projects/term-c.git
revision = v0.1.0
depth = 1

[provide]
dependency_names = termc
```

```meson
termc = dependency('termc')
```
</details>

<details>
<summary><b>Conan</b></summary>

Run `conan create .` in a copy of this repository, then require `termc/0.1.0`
and use `find_package(termc)` with `termc::termc`.
</details>

<details>
<summary><b>vcpkg</b></summary>

[`packaging/vcpkg/ports`](packaging/vcpkg/ports) is an overlay port. It needs
the hash of a release; see the comment in its `portfile.cmake`.

```sh
vcpkg install termc --overlay-ports=packaging/vcpkg/ports
```
</details>

<details>
<summary><b>xmake</b></summary>

[`packaging/xmake/termc.lua`](packaging/xmake/termc.lua) is the package
description. Include it in your `xmake.lua`:

```lua
includes("termc.lua")
add_requires("termc")
target("app")
    add_packages("termc")
```
</details>

<details>
<summary><b>Bazel</b></summary>

```starlark
bazel_dep(name = "termc", version = "0.1.0")
git_override(
    module_name = "termc",
    remote = "https://github.com/hyperupcall-projects/term-c.git",
    tag = "v0.1.0",
)
```

Depend on `@termc//:termc`.
</details>

<details>
<summary><b>Zig</b> (0.15 or later)</summary>

```sh
zig fetch --save git+https://github.com/hyperupcall-projects/term-c.git#v0.1.0
```

```zig
const termc = b.dependency("termc", .{ .target = target, .optimize = optimize });
exe.root_module.linkLibrary(termc.artifact("termc"));
```
</details>

<details>
<summary><b>clib</b></summary>

```sh
clib install hyperupcall-projects/term-c
```

Compile the files in `deps/termc` together with yours.
</details>

<details>
<summary><b>build2</b></summary>

Add `depends: libtermc ^0.1.0` to `manifest` and this repository to
`repositories.manifest`, then `import libs = libtermc%lib{termc}`.
</details>

<details>
<summary><b>No package manager</b></summary>

Copy `include/termc.h` and `src/` into your project and compile `src/*.c`.
</details>

A Windows DLL needs `TERMC_SHARED` defined where it is used. The packages above
do that for you.

## Differences from the JavaScript packages

The test suite replays recorded results of the original packages, so other
differences are bugs.

- `termc_wrap_ansi()` does not convert text to Unicode Normalization Form C.
- `termc_slice_ansi()` does not accept negative positions.
- `termc_emoji_match()` includes a redundant variation selector (U+FE0F) after
  every emoji that Unicode lists one for. emoji-regex does so for a few.
- `termc_string_width()` always leaves out escape sequences. string-width
  counts them if the string only has ones that start with U+009D.
- Numbers in escape sequences are limited to the range of `int`.
- Only the UTF-8 encoding of C1 controls such as U+009B is recognized. The
  single byte 0x9B is not valid UTF-8.
- As in wrap-ansi, underline styles such as `TERMC_SGR_UNDERLINE_CURLY` are
  kept, but not closed and reopened around line breaks.

Character data is from Unicode 18.0.

## Development

```sh
make check                             # or ctest, meson test, bazel test //...
tools/gen_tables.py ucd --download     # regenerate the Unicode tables
cd tests/parity && npm install && npm run generate --silent   # and the recorded results
```

## License

[MPL-2.0](LICENSE). See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for the
packages and data termc is based on.
