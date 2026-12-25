-- For the xmake-repo repository: packages/t/termc/xmake.lua
-- After tagging a release, add its hash: add_versions("0.1.0", "<sha256>")
package("termc")
    set_homepage("https://github.com/hyperupcall-projects/term-c")
    set_description("Terminal string styling, measuring, slicing and wrapping")
    set_license("MPL-2.0")

    add_urls("https://github.com/hyperupcall-projects/term-c/archive/refs/tags/v$(version).tar.gz",
             "https://github.com/hyperupcall-projects/term-c.git")

    add_deps("cmake")

    on_load(function (package)
        if package:config("shared") then
            package:add("defines", "TERMC_SHARED")
        end
    end)

    on_install(function (package)
        local configs = {"-DTERMC_BUILD_CLI=OFF", "-DTERMC_BUILD_TESTS=OFF"}
        table.insert(configs, "-DCMAKE_BUILD_TYPE=" .. (package:is_debug() and "Debug" or "Release"))
        table.insert(configs, "-DBUILD_SHARED_LIBS=" .. (package:config("shared") and "ON" or "OFF"))
        import("package.tools.cmake").install(package, configs)
    end)

    on_test(function (package)
        assert(package:has_cfuncs("termc_version", {includes = "termc.h"}))
    end)
