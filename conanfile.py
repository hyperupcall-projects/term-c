from conan import ConanFile
from conan.tools.cmake import CMake, CMakeToolchain, cmake_layout
from conan.tools.files import copy


class TermcConan(ConanFile):
    name = "termc"
    version = "0.1.0"
    license = "MPL-2.0"
    url = "https://github.com/hyperupcall-projects/term-c"
    homepage = url
    description = "Terminal string styling, measuring, slicing and wrapping"
    topics = ("terminal", "ansi", "unicode", "emoji", "color")
    package_type = "library"
    settings = "os", "arch", "compiler", "build_type"
    options = {"shared": [True, False], "fPIC": [True, False]}
    default_options = {"shared": False, "fPIC": True}
    implements = ["auto_shared_fpic"]
    languages = "C"
    exports_sources = ("CMakeLists.txt", "termc.pc.in", "LICENSE", "THIRD_PARTY_NOTICES.md",
                       "include/*", "src/*")

    def layout(self):
        cmake_layout(self)

    def generate(self):
        tc = CMakeToolchain(self)
        tc.cache_variables["TERMC_BUILD_CLI"] = False
        tc.cache_variables["TERMC_BUILD_TESTS"] = False
        tc.generate()

    def build(self):
        cmake = CMake(self)
        cmake.configure()
        cmake.build()

    def package(self):
        CMake(self).install()
        for name in "LICENSE", "THIRD_PARTY_NOTICES.md":
            copy(self, name, self.source_folder, f"{self.package_folder}/licenses")

    def package_info(self):
        self.cpp_info.libs = ["termc"]
        self.cpp_info.set_property("cmake_file_name", "termc")
        self.cpp_info.set_property("cmake_target_name", "termc::termc")
        self.cpp_info.set_property("pkg_config_name", "termc")
        if self.options.shared:
            self.cpp_info.defines = ["TERMC_SHARED"]
