"""Black-box tests of the compiler and its generated native programs."""

import json
import os
from pathlib import Path
import subprocess
import tempfile
import textwrap
import unittest


ROOT = Path(__file__).resolve().parents[1]
PLEKC = Path(os.environ.get("PLEKC", ROOT / "plekc")).resolve()
EXAMPLES = ROOT / "examples"


class CompilerTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(prefix="C Plek ")
        self.addCleanup(temp.cleanup)
        self.directory = Path(temp.name)
        self.file = self.directory / 'программа "1".plek'

    def source(self, text):
        self.file.write_text(textwrap.dedent(text).strip() + "\n", encoding="utf-8")
        return self.file

    def cli(self, *args, status=0):
        p = subprocess.run(
            [PLEKC, *args],
            text=True, capture_output=True, timeout=15, cwd=self.directory,
        )
        self.assertEqual(p.returncode, status, p.stdout + p.stderr)
        if not status:
            self.assertEqual(p.stderr, "")
        return p

    def invoke(self, command, *args, file=None, status=0):
        return self.cli(command, file or self.file, *args, status=status)

    def failure(self, command="check", level="D2", file=None):
        p = self.invoke(command, "--format=json", "--diagnostics=" + level, file=file, status=1)
        return json.loads(p.stderr)

    def assert_usage(self, text):
        for command in ("check", "build", "run"):
            self.assertRegex(text, rf"(?m)^[ \t]*plekc[ \t]+{command}\b")

    def test_buffers_and_streams(self):
        self.source("""
            #import from [standard] *
            var data: i32[256] = 0
            fn main() {
                let b = read_byte()
                while b != -1 {
                    data[b] = data[b] + b
                    write_byte(data[b])
                    b = read_byte()
                }
                write_error_byte(33)
                exit_process(7)
            }
        """)
        data = bytes(range(256))
        p = subprocess.run([PLEKC, "run", self.file], input=data, capture_output=True, timeout=10)
        self.assertEqual((p.returncode, p.stdout, p.stderr), (7, data, b"!"))

    def test_unicode_access(self):
        self.source("""
            #import from [standard] *
            fn main() {
                let text = "aл🐱"
                print(str_len(text))
                print(code_at(text, 2))
                print(str_len(""))
            }
        """)
        self.assertEqual(self.invoke("run").stdout, "3\n128049\n0\n")
        for index in ("-1", "1"):
            self.source(f'#import from [standard] *\nfn main() {{ print(code_at("x", {index})) }}')
            self.assertEqual(self.failure("run")["code"], "E0204")

    def test_buffer_bounds_and_order(self):
        for index in ("-1", "2"):
            with self.subTest(index=index):
                self.source(f"var a: i32[2] = 0\nfn main() {{ let n = a[{index}] }}")
                self.assertEqual(self.failure()["code"], "E0204")
                self.source(f"""
                    #import from [standard] *
                    var a: i32[2] = 0
                    fn index() -> i32 {{
                        print(1)
                        return {index}
                    }}
                    fn value() -> i32 {{
                        print(2)
                        return 0
                    }}
                    fn main() {{ a[index()] = value() }}
                """)
                p = self.invoke("run", "--format=json", status=1)
                self.assertEqual(p.stdout, "1\n")
                self.assertEqual(json.loads(p.stderr)["code"], "E0204")

    def test_invalid_buffers_and_streams(self):
        for decl in ("var a: i32[0] = 0", "var a: i32[1048577] = 0",
                     "var a: u8[1] = 0", "var a: i32[1] = 1", "var const a: i32[1] = 0"):
            self.source(decl + "\nfn main() {}")
            self.assertEqual(self.failure()["code"], "E0121")
        for stmt in ("let b = a", "a = 1", "let b: i32[1] = 0", "let b = n[0]", "n[0] = 1"):
            self.source("var a: i32[1] = 0\nvar n: i32 = 0\nfn main() { " + stmt + " }")
            self.assertEqual(self.failure()["code"], "E0121")
        for call in ("write_byte(-1)", "write_error_byte(256)", "exit_process(256)"):
            self.source("#import from <st-io> *\nfn main() { " + call + " }")
            self.assertEqual(self.failure("run")["code"], "E0201")
        self.source("fn main() { write_byte(42) }")
        self.assertEqual(self.failure()["code"], "E0032")
        self.source("#import from [standard] *\nfn main() { let n = code_at(\"x\") }")
        self.assertEqual(self.failure()["code"], "E0115")

    def test_cli_help(self):
        for option in ("--help", "-h"):
            with self.subTest(option=option):
                self.assert_usage(self.cli(option).stdout)

    def test_cli_usage_errors(self):
        self.source("fn main() {}")
        for args in [(), ("unknown", self.file), ("check",), ("build",), ("run",)]:
            with self.subTest(args=args):
                p = self.cli(*args, status=2)
                self.assertEqual(p.stdout, "")
                self.assert_usage(p.stderr)

    def test_cli_source_error(self):
        self.source("fn main() { let x: u8 = 256 }")
        p = self.invoke("check", "--format=json", status=1)
        self.assertEqual(p.stdout, "")
        self.assertEqual(json.loads(p.stderr)["code"], "E0201")

    def test_examples(self):
        for name, result in [
            ("main", "13.14\n"), ("neuron", "1.25\n0\n"),
            ("counter", "0\n1\n2\n"), ("pixel", "255\n"),
            ("contracts", "4\n"), ("divide-by-eight", "0\n1\n1\n"),
        ]:
            with self.subTest(name=name):
                self.assertEqual(self.invoke("run", file=EXAMPLES / (name + ".plek")).stdout, result)

    def test_resolution(self):
        p = self.invoke("check", "--format", "json", "--diagnostics=D2", file=EXAMPLES / "main.plek")
        report = json.loads(p.stdout)
        self.assertTrue(report["ok"])
        conversion = next(e for e in report["resolution"] if e["op"] == "convert")
        self.assertEqual((conversion["from"], conversion["type"], conversion["storage"]),
                         ("@int", "@float", "fp32"))

    def test_native_build_and_reproducibility(self):
        self.source("""
            #import from <st-io> *
            fn main() { print(10 + 2 * 3) }
        """)
        exe = self.directory / "result"
        self.invoke("build", "-o", exe)
        self.assertEqual(subprocess.check_output([exe], text=True, timeout=5), "16\n")
        for kind, marker in [("llvm", b"@main("), ("c", b"int main(void)")]:
            with self.subTest(kind=kind):
                output = self.directory / kind
                self.invoke("build", "-o", output, "--emit=" + kind)
                data = output.read_bytes()
                self.assertIn(marker, data)
                self.invoke("build", "--emit=" + kind, "-o", output)
                self.assertEqual(output.read_bytes(), data)

    def test_invalid_build_preserves_source_and_output(self):
        self.source("fn main() {}")
        before = self.file.read_bytes()
        self.invoke("build", "-o", self.file, status=1)
        self.assertEqual(self.file.read_bytes(), before)
        output = self.directory / "output"
        output.write_bytes(b"old")
        self.source("fn main() { let x: u8 = 256 }")
        self.invoke("build", "-o", output, status=1)
        self.assertEqual(output.read_bytes(), b"old")

    def test_core_and_optional_modules(self):
        self.source("fn main() { let x: i32 = 1 }")
        self.invoke("check")
        for body, module in [
            ("print(0)", "st-io"), ('let s = "проверка"', "st-string"),
            ("let b = true", "st-bool"), ("let i: @int = 5", "st-numeric"),
        ]:
            with self.subTest(module=module):
                self.source("fn main() { " + body + " }")
                self.assertIn(module, self.failure()["suggestion"])
                self.source(f"#import from <{module}> *\nfn main() {{ {body} }}")
                self.invoke("check")

    def test_diagnostic_levels(self):
        source = EXAMPLES / "overflow.plek"
        d0 = self.failure(level="D0", file=source)
        self.assertEqual(d0, dict(file=str(source), code="E0201", error="INTEGER_OVERFLOW",
                                  line=4, column=19))
        d1 = self.failure(level="D1", file=source)
        self.assertIn("suggestion", d1)
        self.assertNotIn("operands", d1)
        d2 = self.failure(file=source)
        self.assertEqual(d2["operands"], [250, 10])
        self.assertEqual([(s["name"], s["type"], s["line"]) for s in d2["sources"]],
                         [("a", "u8", 2), ("b", "u8", 3)])
        self.assertEqual((d2["result"], d2["max"], d2["required_bits"]), (260, 255, 9))
        self.assertTrue(d2["write_blocked"])

    def test_static_and_runtime_overflow_agree(self):
        self.source("""
            fn main() {
                let a: u8 = 250
                let b: u8 = 10
                let sum: u8 = a + b
            }
        """)
        static = self.failure()
        self.source("""
            fn add(x: u8, y: u8) -> u8 {
                return x + y
            }
            fn main() {
                let sum: u8 = add(250, 10)
            }
        """)
        self.invoke("check")
        runtime = self.failure("run")

        expected = {
            "code": "E0201", "error": "INTEGER_OVERFLOW", "target": "u8",
            "operator": "+", "operands": [250, 10], "min": 0, "max": 255,
            "result": 260, "required_bits": 9,
        }
        for phase, report, position, declarations in [
            ("static", static, (4, 21), [("a", 2, 9), ("b", 3, 9)]),
            ("runtime", runtime, (2, 14), [("x", 1, 8), ("y", 1, 15)]),
        ]:
            with self.subTest(phase=phase):
                self.assertEqual({key: report[key] for key in expected}, expected)
                self.assertIs(report["write_blocked"], True)
                self.assertEqual(report["file"], str(self.file))
                self.assertEqual((report["line"], report["column"]), position)
                self.assertEqual(len(report["sources"]), 2)
                for i, source in enumerate(report["sources"]):
                    self.assertEqual((source["operand"], source["type"], source["file"]),
                                     (i, "u8", str(self.file)))
                    self.assertEqual((source["name"], source["line"], source["column"]),
                                     declarations[i])

    def test_dynamic_guards(self):
        for expr, a, b, code in [
            ("x + y", 250, 10, "E0201"), ("x - y", 0, 1, "E0201"),
            ("x / y", 12, 0, "E0202"), ("x % y", 1, 0, "E0202"),
        ]:
            with self.subTest(expr=expr):
                self.source(f"""
                    #import from <st-io> *
                    fn calc(x: u8, y: u8) -> u8 {{ return {expr} }}
                    fn main() {{ print(calc({a}, {b})) }}
                """)
                self.invoke("check")
                d = self.failure("run")
                self.assertEqual((d["code"], d["line"], d["file"]), (code, 2, str(self.file)))
                self.assertEqual(d["operands"], [a, b])
                self.assertEqual([s["name"] for s in d["sources"]], ["x", "y"])

    def test_strict_types(self):
        self.source("""
            fn main() {
                let a: u8 = 250
                let b: u16 = 10
                let c: u16 = a + b
            }
        """)
        d = self.failure()
        self.assertEqual((d["code"], d["expected"], d["received"]), ("E0102", "u8", "u16"))
        self.assertEqual((d["line"], d["column"]), (4, 20))
        self.assertEqual([s["type"] for s in d["sources"]], ["u8", "u16"])

    def test_explicit_math(self):
        self.source("""
            #import from <st-io> *
            fn main() {
                let a: u8 = 250
                print(wrapping_add(a, 10))
                print(saturating_add(a, 10))
                print(u16(a) + 10)
                print(10 + u16(a))
                print(-7 / 3)
                print(-7 % 3)
            }
        """)
        self.assertEqual(self.invoke("run").stdout, "4\n255\n260\n260\n-2\n-1\n")

    def test_all_integer_boundaries(self):
        lines = ["#import from <st-io> *", "fn main() {"]
        result = []
        for width in [8, 16, 32, 64, 128]:
            for prefix in ["i", "u"]:
                kind = prefix + str(width)
                lo = -(1 << (width - 1)) if prefix == "i" else 0
                hi = (1 << (width - (prefix == "i"))) - 1
                for n in [lo, hi]:
                    lines.append(f"print({kind}({n}))")
                    result.append(str(n))
                for n in [lo - 1, hi + 1]:
                    self.source(f"fn main() {{ let a: {kind} = {n} }}")
                    self.assertEqual(self.failure()["result"], n)
        self.source("\n".join(lines + ["}"]))
        self.assertEqual(self.invoke("run").stdout.splitlines(), result)

    def test_wide_product(self):
        maximum = 2**128 - 1
        self.source(f"""
            #import from <st-io> *
            fn square(x: u128) -> u128 {{ return x * x }}
            fn main() {{ print(square({maximum})) }}
        """)
        d = self.failure("run")
        self.assertEqual((d["result"], d["required_bits"]), (maximum**2, 256))

    def test_checked_cast(self):
        self.source("""
            #import from <st-io> *
            fn narrow(x: i16) -> u8 { return u8(x) }
            fn main() { print(narrow(-1)) }
        """)
        d = self.failure("run")
        self.assertEqual((d["target"], d["operands"], d["min"]), ("u8", [-1], 0))

    def test_decimal_separators(self):
        self.source("""
            #import from <st-io> *
            fn main() {
                let count: i64 = 9_000_000_000
                let value: fp32 = 1_024.1_25
                print(count)
                print(value)
            }
        """)
        self.assertEqual(self.invoke("run").stdout, "9000000000\n1024.125\n")

    def test_malformed_decimal_locations(self):
        prefix = "    let x = "
        for literal, offset in [
            ("42_", 2), ("1__2", 1), ("1_.0", 1), ("1._0", 1),
            ("1.", 1), ("1..0", 1), ("1.2.3", 3), ("1.2_", 3),
            ("1e3", 1), ("1.2e3", 3),
        ]:
            with self.subTest(literal=literal):
                self.source(f"fn main() {{\n{prefix}{literal}\n}}")
                d = self.failure()
                self.assertEqual((d["code"], d["error"]), ("E0004", "INVALID_NUMBER"))
                self.assertEqual((d["line"], d["column"]), (2, len(prefix) + 1 + offset))

        # A leading dot is a separate token, so the parser rejects it.
        self.source(f"fn main() {{\n{prefix}.5\n}}")
        d = self.failure()
        self.assertEqual((d["code"], d["error"]), ("E0010", "EXPECTED_TOKEN"))
        self.assertEqual((d["line"], d["column"]), (2, len(prefix) + 1))

    def test_decimal_float_range(self):
        for kind, exponent, precision in [("fp32", 128, 24), ("fp64", 1024, 53)]:
            with self.subTest(kind=kind):
                prefix = f"    let x: {kind} = "
                # The largest finite value is one spacing below 2**exponent.
                limit = 1 << exponent
                largest = limit - (1 << (exponent - precision))
                self.source(f"fn main() {{\n{prefix}{largest}.0\n}}")
                self.invoke("check")
                self.source(f"fn main() {{\n{prefix}{limit}.0\n}}")
                d = self.failure()
                self.assertEqual((d["code"], d["error"]), ("E0203", "FLOAT_OVERFLOW"))
                self.assertEqual((d["line"], d["column"]), (2, len(prefix) + 1))

    def test_float_storage(self):
        self.source("""
            #import from [standard] *
            fn main() {
                let i: i16 = 10
                let f: fp32 = 3.5
                let mixed: @float = i + f
                print(mixed)
                let single: fp32 = 16777216.0
                let double: fp64 = fp64(single)
                print(single + 1.0 == single)
                print(double + 1.0 == double)
                print(-2.5)
            }
        """)
        self.assertEqual(self.invoke("run").stdout, "13.5\ntrue\nfalse\n-2.5\n")

    def test_checked_rule(self):
        self.source("""
            #import from <st-io> *
            object @small { storage: u8 convert u16 -> checked }
            fn main() {
                let n: u16 = 300
                let a: @small = n
                print(a)
            }
        """)
        d = self.failure()
        self.assertEqual((d["target"], d["result"], d["max"]), ("@small", 300, 255))
        self.assertEqual(d["sources"][0]["type"], "u16")

    def test_local_package_example(self):
        # A package in the working directory must not shadow the source's sibling.
        (self.directory / "colors.plek").write_text("[package colors]\n")
        example = EXAMPLES / "packages" / "main.plek"
        self.assertEqual(self.invoke("run", file=example).stdout, "260\n")

    def test_package(self):
        package = self.directory / "numbers.plek"
        package.write_text("""[package numbers]
#import from <st-io> *
object @sum {
    storage: u32
    convert u8 -> implicit
    convert u16 -> implicit
}
""")
        self.source("""
            #import from [numbers] *
            fn main() {
                let a: u8 = 250
                let b: u16 = 10
                let x: @sum = a + b
                print(x)
            }
        """)
        self.assertEqual(self.invoke("run").stdout, "260\n")
        package.write_text("[package numbers]\n#import from [numbers] *\n")
        self.assertEqual(self.failure()["error"], "IMPORT_CYCLE")

    def test_ambiguity(self):
        self.source("""
            object @a { storage: i8 convert @b -> implicit }
            object @b { storage: i8 convert @a -> implicit }
            fn main() {
                let x: @a = 1
                let y: @b = 2
                let z = x + y
            }
        """)
        self.assertEqual(self.failure()["error"], "AMBIGUOUS_RULE")

    def test_scopes_and_control_flow(self):
        self.source("""
            #import from [standard] *
            var count: i32 = 0
            fn main() {
                let i = 0
                while i < 5 {
                    count += next(i)
                    i += 1
                }
                print(count)
            }
            fn next(x: i32) -> i32 {
                if x < 2 { return 0 } else { return x }
            }
        """)
        self.assertEqual(self.invoke("run").stdout, "9\n")

    def test_precondition_static_and_runtime(self):
        program = """
            #import from [standard] *
            fn main() {
                print(divide(number(), DIVISOR))
            }
            fn number() -> u32 { return 0 }
            fn divide(x: u32, b: u32) -> u32
                requires b != 0
            {
                print(99)
                return x / b
            }
        """
        self.source(program.replace("DIVISOR", "2 - 2"))
        static = self.failure()
        self.assertEqual((static["code"], static["error"]), ("E0401", "PRECONDITION_FAILED"))
        self.assertEqual((static["function"], static["contract"]), ("divide", "requires b != 0"))
        self.assertEqual((static["file"], static["line"], static["column"]), (str(self.file), 7, 5))
        self.assertEqual(static["call"], dict(file=str(self.file), line=3, column=11))
        self.assertEqual(set(self.failure(level="D0")), {"code", "error", "file", "line", "column"})
        self.assertNotIn("call", self.failure(level="D1"))
        self.source(program.replace("DIVISOR", "number()"))
        self.invoke("check")
        runtime = self.invoke("run", "--format=json", "--diagnostics=D2", status=1)
        self.assertEqual(runtime.stdout, "")
        self.assertEqual(json.loads(runtime.stderr), static)
        text = self.invoke("run", "--diagnostics=D2", status=1).stderr
        self.assertIn(":7:5: E0401 PRECONDITION_FAILED", text)
        self.assertIn("requires b != 0", text)
        self.assertIn(f"call: {self.file}:3:11", text)

    def test_precondition_order_and_argument_effects(self):
        self.source("""
            #import from [standard] *
            fn mark(n: i32) -> i32 {
                print(n)
                return n
            }
            fn f(x: i32, y: i32)
                requires y != 0
                requires x / y > 0
            { print(99) }
            fn main() {
                f(mark(4), mark(2))
                f(mark(5), mark(0))
            }
        """)
        p = self.invoke("run", "--format=json", status=1)
        self.assertEqual(p.stdout, "4\n2\n99\n5\n0\n")
        self.assertEqual(json.loads(p.stderr)["contract"], "requires y != 0")

    def test_precondition_constant_predicates(self):
        for kind, predicate, arg in [
            ("bool", "x", "false"), ("char", "x != 'Ж'", "'Ж'"),
            ("fp32", "x > 0.0", "0.0"), ("u128", "x < 100", str(2**128 - 1)),
            ("u8", "wrapping_add(x, 1) != 0", "255"),
            ("i32", "(x + 1) * 2 >= 1_000", "-1"),
        ]:
            with self.subTest(predicate=predicate):
                self.source(f"""
                    #import from [standard] *
                    fn f(x: {kind}) requires {predicate} {{}}
                    fn main() {{ f({arg}) }}
                """)
                report = self.failure()
                self.assertEqual((report["code"], report["contract"]), ("E0401", "requires " + predicate))

    def test_precondition_declarations(self):
        for predicate, code in [
            ("n", "E0102"), ("local == n", "E0104"), ("global > 0", "E0120"),
            ("other()", "E0120"), ("print(n)", "E0120"),
        ]:
            with self.subTest(predicate=predicate):
                self.source(f"""
                    #import from [standard] *
                    var const global: i32 = 1
                    fn other() -> bool {{ return true }}
                    fn f(n: i32)
                        requires {predicate}
                    {{ let local = n }}
                    fn main() {{}}
                """)
                report = self.failure()
                self.assertEqual((report["code"], report["line"], report["column"]), (code, 5, 14))
                if code == "E0102":
                    self.assertEqual((report["expected"], report["received"]), ("bool", "i32"))
        self.source("""
            #import from [standard] *
            object @n {
                storage: u8
                operator +(a: @n, b: @n) -> @n { return a }
            }
            fn f(x: @n) requires x + x > 0 {}
            fn main() {}
        """)
        self.assertEqual(self.failure()["code"], "E0120")

    def test_postcondition_static_and_runtime(self):
        program = """
            #import from [standard] *
            fn zero() -> i32 { return 0 }
            fn positive() -> i32
                ensures result > 0
            {
                return VALUE
            }
            fn main() { print(positive()) }
        """
        self.source(program.replace("VALUE", "2 - 2"))
        static = self.failure()
        self.assertEqual((static["code"], static["error"]), ("E0402", "POSTCONDITION_FAILED"))
        self.assertEqual((static["function"], static["contract"]), ("positive", "ensures result > 0"))
        self.assertEqual((static["file"], static["line"], static["column"]), (str(self.file), 4, 5))
        self.assertEqual(static["return_site"], dict(file=str(self.file), line=6, column=5))
        self.source(program.replace("VALUE", "zero()"))
        self.invoke("check")
        runtime = self.invoke("run", "--format=json", "--diagnostics=D2", status=1)
        self.assertEqual(runtime.stdout, "")
        self.assertEqual(json.loads(runtime.stderr), static)
        text = self.invoke("run", "--diagnostics=D2", status=1).stderr
        self.assertIn(":4:5: E0402 POSTCONDITION_FAILED", text)
        self.assertIn("ensures result > 0", text)
        self.assertIn(f"return_site: {self.file}:6:5", text)

    def test_postcondition_return_paths_and_entry_values(self):
        program = """
            #import from [standard] *
            fn increment(x: i32) -> i32
                requires x >= 0
                ensures result >= x
                ensures result == x + 1
            {
                if x == 0 {
                    return EARLY
                }
                x += 1
                return LATE
            }
            fn main() {
                print(increment(0))
                print(increment(2))
            }
        """
        self.source(program.replace("EARLY", "1").replace("LATE", "x"))
        self.assertEqual(self.invoke("run").stdout, "1\n3\n")
        for early, late, line, column, output in [("0", "x", 8, 9, ""), ("1", "x - 1", 11, 5, "1\n")]:
            with self.subTest(line=line):
                self.source(program.replace("EARLY", early).replace("LATE", late))
                self.invoke("check")
                p = self.invoke("run", "--diagnostics=D2", "--format=json", status=1)
                self.assertEqual(p.stdout, output)
                report = json.loads(p.stderr)
                self.assertEqual((report["code"], report["line"]), ("E0402", 5))
                self.assertEqual(report["return_site"], dict(file=str(self.file), line=line, column=column))

    def test_postcondition_return_expression_runs_once(self):
        self.source("""
            #import from [standard] *
            var count: i32 = 0
            fn next() -> i32 {
                count += 1
                return count
            }
            fn sample() -> @int
                ensures result > 0
                ensures result < 3
            { return next() }
            fn main() {
                print(sample())
                print(sample())
                print(count)
            }
        """)
        self.assertEqual(self.invoke("run").stdout, "1\n2\n2\n")

    def test_contract_declaration_errors(self):
        for declaration, code in [
            ("fn f() ensures true {}", "E0120"),
            ("fn f(result: i32) -> i32 ensures result > 0 { return 1 }", "E0120"),
            ("fn f() -> i32 requires result == 0 { return 0 }", "E0104"),
            ("fn f() -> i32 ensures result { return 0 }", "E0102"),
            ("fn f() -> i32 ensures true requires true { return 0 }", "E0120"),
            ("fn f() -> i32 ensures print(result) { return 0 }", "E0120"),
            ("fn f() -> i32 ensures true { return result }", "E0104"),
            ("fn f() -> i32 ensures result > n { let n = 1\nreturn 2 }", "E0104"),
            ("object @n { storage: u8 operator +(a: @n, b: @n) -> @n requires true { return a } }", "E0120"),
        ]:
            with self.subTest(declaration=declaration):
                self.source(f"#import from [standard] *\n{declaration}\nfn main() {{}}")
                self.assertEqual(self.failure()["code"], code)
        self.source("#import from [standard] *\nfn main() requires true {}")
        self.assertEqual(self.failure()["code"], "E0120")
        self.source("fn f(n: i32) requires n > 0 {}\nfn main() {}")
        self.assertIn("st-bool", self.failure()["suggestion"])

    def test_contract_arithmetic_and_source_text(self):
        for value, command in [("255", "check"), ("get()", "run")]:
            self.source(f"""
                #import from [standard] *
                fn get() -> u8 {{ return 255 }}
                fn f() -> u8 ensures result + 1 > 0 {{ return {value} }}
                fn main() {{ print(f()) }}
            """)
            failure = self.failure(command)
            self.assertEqual((failure["code"], failure["result"]), ("E0201", 256))
        self.source("""
            #import from [standard] *
            fn f(x: char) -> char
                ensures (result != 'Ж') // only the expression is part of the clause
            { return x }
            fn main() { print(f('Ж')) }
        """)
        self.assertEqual(self.failure("run")["contract"], "ensures (result != 'Ж')")

    def test_postcondition_recursion_and_native_build(self):
        self.source("""
            #import from [standard] *
            fn sum(n: u32) -> u32
                requires n <= 10
                ensures result >= n
            {
                if n == 0 { return 0 }
                return n + sum(n - 1)
            }
            fn main() { print(sum(5)) }
        """)
        exe = self.directory / "result"
        self.invoke("build", "-o", exe)
        self.assertEqual(subprocess.check_output([exe], text=True, timeout=5), "15\n")
        for kind in ("c", "llvm"):
            output = self.directory / ("sum." + kind)
            self.invoke("build", "--emit=" + kind, "-o", output)
            self.assertTrue(output.stat().st_size)

    def test_contract_words_remain_identifiers(self):
        self.source("""
            #import from [standard] *
            fn requires(ensures: i32) -> i32 { return ensures }
            fn valid() requires true {}
            fn main() {
                valid()
                let result = requires(7)
                print(result)
            }
        """)
        self.assertEqual(self.invoke("run").stdout, "7\n")

    def test_argument_order(self):
        self.source("""
            #import from <st-io> *
            var x: i32 = 1
            fn change() -> i32 {
                x += 1
                return x
            }
            fn show(a: i32, b: i32) {
                print(a)
                print(b)
            }
            fn main() {
                show(x, change())
                show(change(), change())
            }
        """)
        self.assertEqual(self.invoke("run").stdout, "1\n2\n3\n4\n")

    def test_unicode_and_escapes(self):
        self.source(r"""
            #import from [standard] *
            fn text() -> str { return "Си \"Плек\"\n🌱" }
            fn main() {
                print(text())
                print('Ж')
                print("")
                print("a\0b")
            }
        """)
        self.assertEqual(self.invoke("run").stdout, 'Си "Плек"\n🌱\nЖ\n\na\0b\n')
        self.source('fn main() { let x = "я" ; }')
        self.assertEqual(self.failure()["column"], 25)
        self.file.write_bytes(b'fn main() { let s = "\xf0\x80" }')
        self.assertEqual(self.failure()["error"], "INVALID_SOURCE")

    def test_rejections(self):
        cases = [
            ("let x = 1", "INVALID_SCOPE"),
            ("fn main() { var x: i32 = 1 }", "INVALID_SCOPE"),
            ("fn main() { let const x = 1\n x = 2 }", "CONST_ASSIGNMENT"),
            ("fn main() { let x = 1\n let x = 2 }", "DUPLICATE_NAME"),
            ("fn main() { let a = a }", "UNKNOWN_VARIABLE"),
            ("fn main() { let a = 1 / 0 }", "DIVISION_BY_ZERO"),
            ("fn main() { let a = -i8(-128) }", "INTEGER_OVERFLOW"),
            ("fn main() { let a = 'ab' }", "INVALID_CHAR"),
            ('fn main() { let a = "no }', "UNCLOSED_LITERAL"),
            ("fn main() { let x = }", "EXPECTED_TOKEN"),
            ("fn main() { return\n let x = 1 }", "UNREACHABLE"),
            ("fn main() { unknown(1) }", "UNKNOWN_FUNCTION"),
            ("fn f() -> i8 { }\nfn main() {}", "MISSING_RETURN"),
            ("fn f(x: u8) {}\nfn main() { f() }", "ARGUMENT_COUNT"),
            ("fn main() { let n = 1 + 1.0 }", "TYPE_MISMATCH"),
            ("fn main() { let x: int = 0 }", "UNKNOWN_TYPE"),
            ("fn main() { let x = " + "1+" * 500 + "1 }", "TOO_DEEP"),
        ]
        for text, name in cases:
            with self.subTest(error=name):
                self.source(text)
                self.assertEqual(self.failure()["error"], name)


if __name__ == "__main__":
    unittest.main()
