const std = @import("std");

pub fn build(b: *std.Build) void {
    const target = b.standardTargetOptions(.{});
    const optimize = b.standardOptimizeOption(.{});
    const linkage = b.option(std.builtin.LinkMode, "linkage", "static or dynamic") orelse .static;

    const lib = b.addLibrary(.{
        .name = "termc",
        .linkage = linkage,
        .root_module = module(b, target, optimize, &.{
            "src/ansi.c", "src/detect.c",  "src/regex.c", "src/slice.c",
            "src/style.c", "src/unicode.c", "src/util.c",  "src/wrap.c",
        }, &.{ "-std=c99", "-DTERMC_BUILDING", if (linkage == .dynamic) "-DTERMC_SHARED" else "" }),
    });
    lib.installHeader(b.path("include/termc.h"), "termc.h");
    b.installArtifact(lib);

    const cli = b.addExecutable(.{
        .name = "strip-ansi",
        .root_module = module(b, target, optimize, &.{"cli/strip-ansi.c"}, &.{"-std=c99"}),
    });
    cli.root_module.linkLibrary(lib);
    b.installArtifact(cli);

    const test_step = b.step("test", "Run the tests");
    inline for (.{ "test_termc", "test_parity" }) |name| {
        const exe = b.addExecutable(.{
            .name = name,
            .root_module = module(b, target, optimize, &.{"tests/" ++ name ++ ".c"}, &.{"-std=c99"}),
        });
        exe.root_module.linkLibrary(lib);
        const run = b.addRunArtifact(exe);
        run.addFileArg(b.path("tests/parity/cases.txt"));
        test_step.dependOn(&run.step);
    }
}

fn module(
    b: *std.Build,
    target: std.Build.ResolvedTarget,
    optimize: std.builtin.OptimizeMode,
    files: []const []const u8,
    flags: []const []const u8,
) *std.Build.Module {
    const m = b.createModule(.{ .target = target, .optimize = optimize, .link_libc = true });
    m.addIncludePath(b.path("include"));
    m.addCSourceFiles(.{ .files = files, .flags = flags });
    return m;
}
