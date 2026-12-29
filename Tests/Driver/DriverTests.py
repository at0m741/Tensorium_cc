#!/usr/bin/env python3
"""Exercise the native driver using real C fixtures and native tool processes."""
import argparse
import os
import re
import shlex
from pathlib import Path
import shutil
import subprocess
import tempfile


class Tests:
    def __init__(self, args, directory):
        self.args = args
        self.directory = Path(directory)
        self.fixtures = Path(args.fixtures)
        self.environment = dict(os.environ)
        self.temporary = self.directory / "temp"
        self.temporary.mkdir()
        self.environment["TMPDIR"] = str(self.temporary)
        self.flags = [f"--cc1={args.cc1}", f"--tensorium-opt={args.optimizer}",
                      f"--mlir-translate={args.translator}", f"--clang={args.clang}"]

    def run(self, command, status=0, contains=None):
        result = subprocess.run([str(item) for item in command], cwd=self.directory,
                                env=self.environment, text=True,
                                stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                timeout=30)
        assert result.returncode == status, (command, result.returncode,
                                              result.stdout, result.stderr)
        if contains:
            assert contains in result.stderr, (contains, result.stderr)
        return result

    def driver(self, *arguments, status=0, contains=None, configured=True):
        result = self.run([self.args.driver] + (self.flags if configured else []) +
                          [str(item) for item in arguments], status, contains)
        assert not list(self.directory.glob("*.tmp-*")), "staged output leaked"
        assert not list(self.temporary.glob("tensoriumcc-*")), "workspace leaked"
        return result

    def source(self, name):
        return self.fixtures / name

    def includes(self):
        return "-I" + str(self.fixtures / "include")

    def multi_source(self):
        result = self.driver("-v", self.includes(), self.source("main.c"), self.source("helper.c"),
                             "-o", "program")
        assert result.stderr.count('"-cc1"') == 2, result.stderr
        assert result.stderr.count('"--emit-mlir"') == 2, result.stderr
        self.run([self.directory / "program"])

    def floating_scalars(self):
        fixtures = self.fixtures.parent.parent / "CodeGen" / "Floating"
        for level in ("-O0", "-O2"):
            for name in ("conversions", "arithmetic", "comparisons", "conditions"):
                self.driver(level, "-std=c99", "-Wall", "-Wextra", "-Werror",
                            fixtures / "valid" / (name + ".c"), "-o", name)
                self.run([self.directory / name])
            self.run([self.args.clang, level, "-c", fixtures / "abi" / "scalars.c",
                      "-o", "runner.o"])
            self.driver(level, fixtures / "valid" / "scalars.c", "runner.o",
                        "-o", "scalars")
            self.run([self.directory / "scalars"])

    def operators(self):
        fixtures = self.fixtures.parent.parent / "CodeGen" / "Operators" / "valid"
        for source in sorted(fixtures.glob("*.c")):
            self.driver("-O2", source, "-o", "operators")
            self.run([self.directory / "operators"])

    def switch(self):
        fixtures = self.fixtures.parent.parent / "Switch" / "valid"
        ir = self.run([self.args.cc1, "--emit-mlir", fixtures / "dispatch.c"]).stdout
        dispatch = ir.split("func.func @main")[0]
        assert "cf.switch" in dispatch and "tensorium.alloca" not in dispatch, ir
        targets = re.findall(r"^\s*[01]:\s*(\^\w+)", dispatch, re.MULTILINE)
        assert len(targets) == 2 and targets[0] == targets[1], ir
        for source in sorted(fixtures.glob("*.c")):
            for optimization in ("-O0", "-O2"):
                self.driver(optimization, source, "-o", "switch-program")
                self.run([self.directory / "switch-program"])

    def literals(self):
        fixtures = self.fixtures.parent.parent / "CodeGen" / "Literals" / "valid"
        for source in sorted(fixtures.glob("*.c")):
            self.driver("-O2", source, "-o", "literals")
            self.run([self.directory / "literals"])
        linkage = fixtures.parent / "linkage"
        for optimization in ("-O0", "-O2"):
            self.driver(optimization, linkage / "main.c", linkage / "definitions.c",
                        "-o", "literal-globals")
            self.run([self.directory / "literal-globals"])

    def variadic(self):
        fixtures = self.fixtures.parent.parent / "CodeGen" / "Variadic"
        expected = ("Hello -7 4294967295 -123 1234567890123\n"
                    "-3 255 -1234 65535\nbuffer A %\nplain\ncount\n"
                    "x = 3.140000\ny = 42.125\n42 3.140000 Tensorium\n")
        for optimization in ("-O0", "-O2"):
            self.driver(optimization, fixtures / "valid" / "printf.c", "-o", "printf-program")
            result = self.run([self.directory / "printf-program"])
            assert result.stdout == expected and result.stderr == "", result
            # The platform compiler supplies a reference va_list consumer.
            self.run([self.args.clang, optimization, "-c", fixtures / "VariadicRuntime.c",
                      "-o", "variadic-runtime.o"])
            self.driver(optimization, fixtures / "valid" / "abi.c", "variadic-runtime.o",
                        "-o", "abi-program")
            self.run([self.directory / "abi-program"])

    def system_headers(self):
        sources = self.fixtures.parent.parent / "Frontend" / "SystemHeaders"
        expected = {"all": "Tensorium 9 42 2147483647 8\n",
                    "stdio": "read tensorium\n1.25 42.125\n"}
        headers = ("stddef", "stdint", "stdbool", "limits", "assert",
                   "stdio", "stdlib", "string", "all")
        for optimization in ("-O0", "-O2"):
            for name in headers:
                build = self.driver(optimization, sources / (name + ".c"), "-o", name)
                assert "overriding the module target triple" not in build.stderr, build
                result = self.run([self.directory / name])
                assert result.stdout == expected.get(name, "") and not result.stderr, result
        self.driver("-nostdinc", sources / "all.c", status=1,
                    contains="include file 'stddef.h' not found")
        self.driver("-nostdinc", "-isystem", sources / "system", "-I", sources / "user",
                    sources / "search.c", "-o", "search", contains="#warning user warning")
        self.run([self.directory / "search"])
        self.driver("-isysroot", sources / "sdk", "-c", sources / "sysroot.c")
        ir = self.run([self.args.cc1, "--emit-mlir", sources / "all.c"]).stdout
        assert "@malloc" in ir and "@printf" in ir, ir
        assert "@qsort" not in ir and "@__stdoutp" not in ir, ir

    def initializers(self):
        fixtures = self.fixtures.parent.parent / "CodeGen" / "Initializers" / "valid"
        expected = {"dot": "Result = 32.000000\n",
                    "floating_array": "-0.0 0.0 -0.0 0.0\n"}
        for optimization in ("-O0", "-O2"):
            for source in sorted(fixtures.glob("*.c")):
                self.driver(optimization, source, "-o", "initializers")
                result = self.run([self.directory / "initializers"])
                assert result.stdout == expected.get(source.stem, ""), result

    def conversion_warnings(self):
        source = self.fixtures.parent.parent / "Sema" / "fixtures" / "conversions" / "native.c"
        group = "[-Wimplicit-int-conversion]"
        for flags, enabled in (((), True),
                               (("-Wimplicit-int-conversion", "-Wno-implicit-int-conversion"), False),
                               (("-Wno-implicit-int-conversion", "-Wimplicit-int-conversion"), True)):
            result = self.driver("-fno-color-diagnostics", *flags, source,
                                 "-o", "conversion-program")
            assert (group in result.stderr) == enabled, result.stderr
            if enabled:
                assert "note:" in result.stderr and "use a wider return type" in result.stderr
            self.run([self.directory / "conversion-program"])
        result = self.driver("-Wno-implicit-int-conversion", "-c", source,
                             "-o", "conversion.o")
        assert group not in result.stderr, result.stderr
        self.driver("-Wunknown-tensorium-warning", source, status=1,
                    contains="unsupported option")
        result = self.driver("-Werror=implicit-int-conversion", "-c", source,
                             "-o", "narrow.o", status=1, contains="error: implicit return")
        assert "note:" in result.stderr and group in result.stderr, result.stderr
        self.driver("-Wno-error=implicit-int-conversion", "-Werror", "-c", source,
                    "-o", "narrow.o", contains="warning: implicit return")

    def warning_groups(self):
        source = self.fixtures.parent.parent / "Sema" / "fixtures" / "warning_groups.c"
        result = self.driver("-Wall", "-Wextra", source, "-o", "groups")
        assert result.stderr.count("[-Wunused-variable]") == 1, result.stderr
        assert result.stderr.count("[-Wunused-parameter]") == 1, result.stderr
        self.run([self.directory / "groups"])

        result = self.driver("-Werror", "-Wno-unused-parameter", "-Wextra",
                             "-Wall", "-c", source, "-o", "failed.o", status=1,
                             contains="error: unused variable 'spare'")
        assert "[-Wunused-parameter]" not in result.stderr, result.stderr
        assert not (self.directory / "failed.o").exists()
        result = self.driver("-Wextra", "-Wno-extra", "-Wall", "-Wno-unused-variable",
                             "-Werror", "-c", source, "-o", "silent.o")
        assert "[-Wunused-" not in result.stderr, result.stderr

        result = self.driver("-Werror=all", "-Wno-error=unused-parameter", "-Wextra",
                             "-Werror", "-c", source, "-o", "mixed.o", status=1,
                             contains="error: unused variable 'spare'")
        assert "warning: unused parameter 'ignored'" in result.stderr, result.stderr
        self.driver("-Werror=unused-parameter", "-Wno-error", "-c", source,
                    "-o", "promoted.o", status=1, contains="error: unused parameter")
        result = self.driver("-Werror=unused-variable", "-Wno-unused-variable",
                             "-Wno-error=extra", "-c", source, "-o", "disabled.o")
        assert "[-Wunused-" not in result.stderr, result.stderr
        self.driver("-Werror=unknown", source, status=1, contains="unsupported option")

    def object_link(self):
        self.driver(self.includes(), "-c", self.source("helper.c"), "-o", "helper.o")
        assert (self.directory / "helper.o").stat().st_size > 0
        self.driver(self.includes(), self.source("main.c"), "helper.o", "-o", "mixed")
        self.run([self.directory / "mixed"])
        self.driver(self.includes(), "-c", self.source("main.c"), "-o", "main.o")
        # Object-only linking must not depend on frontend/MLIR tools.
        self.driver("--cc1=/missing/cc1", "--tensorium-opt=/missing/opt",
                    "--mlir-translate=/missing/translate", "main.o", "helper.o",
                    "-o", "objects")
        self.run([self.directory / "objects"])

    def assembly(self):
        self.driver(self.includes(), "-S", self.source("main.c"), "-o", "main.s")
        assert "main" in (self.directory / "main.s").read_text()
        self.run([self.args.clang, "-c", "main.s", "-o", "main.o"])
        self.driver(self.includes(), self.source("helper.c"), "main.o", "-o", "assembly")
        self.run([self.directory / "assembly"])

    def default_outputs(self):
        self.driver(self.source("standalone.c"))
        self.run([self.directory / "a.out"])
        self.driver("-c", self.includes(), self.source("main.c"), self.source("helper.c"))
        assert (self.directory / "main.o").exists()
        assert (self.directory / "helper.o").exists()
        self.driver("main.o", "helper.o", "-oprogram")
        self.run([self.directory / "program"])
        self.driver("-S", self.source("standalone.c"))
        assert (self.directory / "standalone.s").exists()

    def archive(self):
        self.driver("-c", self.source("library.c"), "-o", "library.o")
        self.run([self.args.ar, "rcs", "libsample.a", "library.o"])
        self.driver(self.includes(), self.source("library_main.c"), "libsample.a", "-o", "archive")
        self.run([self.directory / "archive"])
        self.driver(self.includes(), self.source("library_main.c"), "-L", self.directory,
                    "-l", "sample", "-o", "library_search")
        self.run([self.directory / "library_search"])

    def paths(self):
        odd = self.directory / "source space ' $(touch SHELL_MARKER);`touch MARKER2`.c"
        shutil.copy2(self.source("standalone.c"), odd)
        destination = self.directory / "result space ' $(touch OUTPUT_MARKER)"
        self.driver(odd, "-o", destination)
        self.run([destination])
        for marker in ("SHELL_MARKER", "MARKER2", "OUTPUT_MARKER"):
            assert not (self.directory / marker).exists()
        shutil.copy2(self.source("standalone.c"), self.directory / "-leading.c")
        self.driver("-c", "--", "-leading.c")
        assert (self.directory / "-leading.o").exists()
        include = self.directory / "include with spaces"
        shutil.copytree(self.fixtures / "include", include)
        self.driver("-I", include, self.source("main.c"), self.source("helper.c"), "-o", "includes")
        self.run([self.directory / "includes"])
        # Resolve '..' after following the directory symlink, as the OS does.
        real = self.directory / "real"
        (real / "inner").mkdir(parents=True)
        (self.directory / "link").symlink_to(real / "inner", target_is_directory=True)
        shutil.copy2(self.source("standalone.c"), real / "selected.c")
        shutil.copy2(self.source("invalid.c"), self.directory / "selected.c")
        self.driver("link/../selected.c", "-o", "through_symlink")
        self.run([self.directory / "through_symlink"])

    def errors(self):
        for arguments, diagnostic in [
            ([], "no input files"),
            (["-o"], "expected an argument"),
            (["-I"], "expected an argument"),
            (["-O4"], "unsupported option"),
            (["--target=other"], "unsupported option"),
            (["input.cpp"], "unsupported input"),
            (["missing.c"], "regular file"),
            (["--clang=", self.source("standalone.c")], "empty tool path"),
            (["-c", "-S", self.source("standalone.c")], "cannot be combined"),
            (["-c", "-o", "one.o", self.source("main.c"), self.source("helper.c")], "multiple sources"),
            (["-c", "object.o"], "accept only C sources"),
            (["-o", "-", self.source("standalone.c")], "not supported"),
        ]:
            self.driver(*arguments, status=1, contains=diagnostic)

    def failures(self):
        output = self.directory / "preserved.o"
        sentinel = b"preserve the existing output\n"
        for tool in ("cc1", "tensorium-opt", "mlir-translate", "clang"):
            output.write_bytes(sentinel)
            self.driver(f"--{tool}={self.args.fail_tool}", "-c", self.source("standalone.c"),
                        "-o", output, status=37, contains="intentional driver test tool failure")
            assert output.read_bytes() == sentinel
        # A valid C expression outside CC1's subset must also fail: no Clang C fallback.
        for name in ("invalid.c", "unsupported.c", "missing_symbol.c"):
            output.write_bytes(sentinel)
            self.driver(self.source(name), "-o", output, status=1, contains="error:")
            assert output.read_bytes() == sentinel
        for tool in ("cc1", "tensorium-opt", "mlir-translate", "clang"):
            self.driver(f"--{tool}=/definitely/missing/tool", self.source("standalone.c"),
                        "-o", "absent", status=1, contains="cannot execute tool")
            assert not (self.directory / "absent").exists()
        spaced_tool = self.directory / "failing tool with spaces"
        shutil.copy2(self.args.fail_tool, spaced_tool)
        self.driver(f"--clang={spaced_tool}", self.source("standalone.c"), status=37,
                    contains="intentional driver test tool failure")

    def help(self):
        result = self.driver("--cc1=/missing", "--help", configured=False)
        assert "Usage: " + Path(self.args.driver).name in result.stdout
        assert self.driver("--version", configured=False).stdout.startswith(Path(self.args.driver).name + " ")

    def optimization(self):
        result = self.driver("-v", "-O2", self.includes(), self.source("main.c"),
                             self.source("helper.c"), "-o", "optimized")
        for phase in ("--emit-mlir", "--convert-tensorium-to-llvm", "--mlir-to-llvmir"):
            assert phase in result.stderr
        for phase in ('"--emit-mlir"', '"-x" "ir"'):
            commands = [line for line in result.stderr.splitlines() if phase in line]
            assert len(commands) == 2 and all('"-O2"' in line for line in commands), result
        self.run([self.directory / "optimized"])

    def preflight(self):
        source = self.directory / "source.c"
        shutil.copy2(self.source("standalone.c"), source)
        content = source.read_bytes()
        for alias in (source, self.directory / "hard.o", self.directory / "symbolic.o"):
            if alias.name == "hard.o": os.link(source, alias)
            if alias.name == "symbolic.o": alias.symlink_to(source)
            self.driver("-c", source, "-o", alias, status=1, contains="overwrite input")
            assert source.read_bytes() == content
        first = self.directory / "first"
        second = self.directory / "second"
        first.mkdir()
        second.mkdir()
        for directory in (first, second):
            shutil.copy2(source, directory / "same.c")
        self.driver("-c", first / "same.c", second / "same.c", status=1,
                    contains="same output")
        assert not (self.directory / "same.o").exists()
        self.driver(source, "-o", first, status=1, contains="output is a directory")

    def frontend_modes(self):
        source = self.source("helper.c")
        for flags in (("-fsyntax-only",), ("-cc1",)):
            result = self.driver(*flags, self.includes(), source, configured=False)
            assert result.stdout == "" and result.stderr == ""
            assert not (self.directory / "a.out").exists()
        # Semantic checking must not invoke unsupported CodeGen operations.
        self.driver("-fsyntax-only", self.source("unsupported.c"), configured=False)
        for flags in (("--emit-mlir",), ("-cc1", "--emit-mlir")):
            result = self.driver(*flags, self.includes(), source, configured=False)
            assert "func.func @add" in result.stdout
        fixture = self.source("optimization.c")
        raw = self.driver("--emit-mlir", fixture, configured=False).stdout
        assert raw.count("arith.addi") == 3, raw
        for level in ("-O2", "-O3", "-Os", "-Oz"):
            result = self.driver(level, fixture, "--emit-mlir", configured=False)
            assert result.stdout.count("arith.addi") == 1, result
            assert "func.func @mix" in result.stdout and not result.stderr, result
        result = self.driver("-cc1", "--emit-mlir", fixture, "-O1", configured=False)
        assert "arith.constant 0" not in result.stdout and "func.func @identity" in result.stdout
        result = self.driver("--emit-mlir", "-O2", fixture, "-O0", configured=False)
        assert result.stdout == raw, result
        self.driver("--emit-mlir", fixture, "-O4", configured=False, status=1,
                    contains="unknown option '-O4'")
        for flag, marker in (("--dump-ast", "TranslationUnit"),
                             ("--dump-sema", "TranslationUnit"),
                             ("--dump-tokens", "add"), ("-E", "add")):
            assert marker in self.driver(flag, self.includes(), source, configured=False).stdout
        self.driver("-fsyntax-only", "--emit-mlir", source, configured=False,
                    status=1, contains="output options cannot be combined")
        # A frontend-looking output filename is still a native -o argument.
        self.driver(self.source("standalone.c"), "-o", "--emit-mlir")
        self.run([self.directory / "--emit-mlir"])

    def write(self):
        for optimization in ("-O0", "-O2"):
            self.driver(optimization, self.source("write.c"), "-o", "write-program")
            result = self.run([self.directory / "write-program"])
            assert result.stdout == "Hi\n", result.stdout
            assert result.stderr == "", result.stderr
            self.driver(optimization, self.source("write_string_globals.c"),
                        "-o", "write-strings")
            result = self.run([self.directory / "write-strings"])
            assert result.stdout == "Hi\nHi\n", result.stdout
            assert result.stderr == "", result.stderr
            self.driver(optimization, self.source("write_string_arrays.c"),
                        "-o", "write-arrays")
            result = self.run([self.directory / "write-arrays"])
            assert result.stdout == "Hi\n" * 4, result.stdout
            assert result.stderr == "", result.stderr

    def write_array(self):
        for optimization in ("-O0", "-O2"):
            self.driver(optimization, self.source("write_global_array.c"), "-o", "write-array")
            result = self.run([self.directory / "write-array"])
            assert result.stdout == "Hi\n", result.stdout
            assert result.stderr == "", result.stderr

    def sibling_tools(self):
        # No tool overrides: exercise sibling cc1/optimizer and configured tools.
        result = self.driver("-v", self.source("standalone.c"), "-o", "sibling", configured=False)
        # CTest can use a symlink to the build tree. Compare the executables
        # in the verbose commands with siblings of the resolved driver.
        tool_dir = Path(self.args.driver).resolve().parent
        tools = {Path(shlex.split(line)[0]).resolve()
                 for line in result.stderr.splitlines() if line.startswith('"')}
        for name in ("cc1", "tensorium-opt"):
            expected = (tool_dir / name).resolve()
            assert expected in tools, (expected, result.stderr)
        self.run([self.directory / "sibling"])


def main():
    parser = argparse.ArgumentParser()
    for name in ("driver", "cc1", "optimizer", "translator", "clang", "fail-tool", "fixtures", "scratch", "case"):
        parser.add_argument("--" + name, required=True)
    parser.add_argument("--ar")
    args = parser.parse_args()
    Path(args.scratch).mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=args.case + "-", dir=args.scratch) as directory:
        getattr(Tests(args, directory), args.case)()


if __name__ == "__main__":
    main()
