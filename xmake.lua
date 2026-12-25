set_project("termc")
set_version("0.1.0")
set_languages("c99")
add_rules("mode.debug", "mode.release")

target("termc")
    set_kind("$(kind)")
    add_files("src/*.c")
    add_headerfiles("include/termc.h")
    add_includedirs("include", {public = true})
    add_defines("TERMC_BUILDING")
    if is_kind("shared") then
        add_defines("TERMC_SHARED", {public = true})
    end

target("strip-ansi")
    set_kind("binary")
    add_files("cli/strip-ansi.c")
    add_deps("termc")

target("test_termc")
    set_kind("binary")
    set_default(false)
    add_files("tests/test_termc.c")
    add_deps("termc")
    add_tests("default")
