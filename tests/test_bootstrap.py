"""Rebuild the compiler from source and exercise the resulting executables."""

import subprocess
import tempfile
import textwrap
import unittest
from pathlib import Path

from test_native import EXPECTED, INPUT, LINUX_X64, NO_TOOLS, PLEKC, ROOT, SAMPLE, check_elf


SOURCE = ROOT / "bootstrap" / "plekc.plek"
IMPORT = "#import from [standard] *\n"


@unittest.skipUnless(LINUX_X64, "bootstrap programs target Linux x86-64")
class BootstrapTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp = tempfile.TemporaryDirectory(prefix="C Plek stage ")
        cls.addClassCleanup(temp.cleanup)
        cls.folder = Path(temp.name)
        cls.stage1, cls.stage2, cls.stage3 = [cls.folder / f"stage{i}" for i in range(1, 4)]
        subprocess.run([PLEKC, "build", SOURCE, "--backend=native", "-o", cls.stage1],
                       cwd=cls.folder, env=NO_TOOLS, capture_output=True, timeout=15, check=True)
        for compiler, output in [(cls.stage1, cls.stage2), (cls.stage2, cls.stage3)]:
            p = cls.execute(compiler, SOURCE.read_bytes())
            if p.returncode or p.stderr:
                raise RuntimeError(p.stderr)
            output.write_bytes(p.stdout)
            output.chmod(0o700)

    @classmethod
    def execute(cls, binary, data=b""):
        return subprocess.run([binary], input=data, capture_output=True, cwd=cls.folder,
                              env=NO_TOOLS, timeout=10)

    def compile_program(self, compiler, source):
        p = self.execute(compiler, source)
        self.assertEqual((p.returncode, p.stderr), (0, b""))
        check_elf(self, p.stdout)
        output = self.folder / "result"
        output.write_bytes(p.stdout)
        output.chmod(0o700)
        return output

    def test_fixed_point(self):
        for stage in (self.stage1, self.stage2, self.stage3):
            check_elf(self, stage.read_bytes())
        self.assertEqual(self.stage2.read_bytes(), self.stage3.read_bytes())
        # The two independent emitters currently agree instruction for instruction.
        self.assertEqual(self.stage1.read_bytes(), self.stage2.read_bytes())

    def test_self_compiler_uses_the_supplied_source(self):
        source = SOURCE.read_bytes().replace(b'"missing main"', b'"no entry"')
        variant = self.compile_program(self.stage3, source)
        self.assertNotEqual(variant.read_bytes(), self.stage3.read_bytes())
        p = self.execute(variant, b"fn leaf() {}")
        self.assertEqual((p.returncode, p.stdout), (1, b""))
        self.assertIn(b"no entry", p.stderr)
        self.assertEqual(self.execute(variant, SOURCE.read_bytes()).stdout, self.stage3.read_bytes())

    def test_independent_programs(self):
        for compiler in (self.stage2, self.stage3):
            program = self.compile_program(compiler, textwrap.dedent(SAMPLE).encode())
            result = self.execute(program, INPUT)
            self.assertEqual((result.returncode, result.stdout, result.stderr), EXPECTED)
            sample = (ROOT / "examples" / "bootstrap.plek").read_bytes()
            for digits in [b"42", b"09", b"99"]:
                program = self.compile_program(compiler, sample.replace(b"42", digits))
                result = self.execute(program)
                self.assertEqual((result.returncode, result.stdout, result.stderr),
                                 (0, b"%d\n" % int(digits), b""))

    def test_recursion_scope_and_types(self):
        src = """
            fn odd(n: i32) -> bool {
                if n == 0 { return false }
                return even(n - 1)
            }
            fn even(n: i32) -> bool {
                if n == 0 { return true }
                return odd(n - 1)
            }
            fn label() -> str { return "xyz" }
            fn main() {
                if odd(11) {
                    let x = -2147483648
                    print(x)
                    print(x % -1)
                }
                let x: str = label()
                print(code_at(x, 1))
            }
        """
        p = self.execute(self.compile_program(self.stage3, (IMPORT + src).encode()))
        self.assertEqual((p.returncode, p.stdout, p.stderr), (0, b"-2147483648\n0\n121\n", b""))

    def test_runtime_checks(self):
        for stmt, code in [
            ("print(x / -1)", "E0201"), ("print(0 - x)", "E0201"),
            ("print(x * x)", "E0201"), ("print(1 % 0)", "E0202"),
            ("a[-1] = side()", "E0204"), ("print(a[2])", "E0204"),
            ('print(code_at("x", 1))', "E0204"), ("write_byte(256)", "E0201"),
            ("x += -1", "E0201"), ("x -= 1", "E0201"),
            ("x *= 2", "E0201"), ("x /= 0", "E0202"),
            ("x %= 0", "E0202"), ("x /= -1", "E0201"),
        ]:
            with self.subTest(stmt=stmt):
                src = IMPORT + f"""
                    var a: i32[2] = 0
                    var x: i32 = -2147483648
                    fn side() -> i32 {{
                        print(1)
                        return 2
                    }}
                    fn main() {{ {stmt} }}
                """
                p = self.execute(self.compile_program(self.stage3, src.encode()))
                self.assertEqual((p.returncode, p.stdout, p.stderr), (1, b"", (code+"\n").encode()))

    def test_separators_const_and_compound_assignment(self):
        src = """
            var const limit: i32 = 1_000
            var total: i32 = 10
            var data: i32[1_0] = 0
            fn bump(a: i32) -> i32 {
                a += 3
                a -= 1
                a *= 4
                a /= 2
                a %= 7
                return a
            }
            fn side() -> i32 {
                total = 100
                return 5
            }
            fn main() {
                total += side()
                print(total)
                print(limit + bump(3))
                data[0] = 2_147_483_647
                data[0] = data[0] - 2_147_483_640
                print(data[0])
                if true { let const tmp = 40_0 }
                if true {
                    let tmp = -2147_483_648
                    tmp += 1_0
                    print(tmp)
                }
            }
        """
        p = self.execute(self.compile_program(self.stage3, (IMPORT + src).encode()))
        self.assertEqual((p.returncode, p.stdout, p.stderr), (0, b"15\n1003\n7\n-2147483638\n", b""))

    def test_invalid_input_never_emits_an_image(self):
        for src in [
            "", "fn main(", "fn main() {", "fn main(x:i32) {}", "fn main() {}\nfn main() {}",
            "var a:i32[0] = 0\nfn main() {}", "fn main() { let x = missing }",
            "fn main() { let x = true + 1 }", "fn main() { let x = 2147483648 }",
            "fn main() { print(1,2) }", "fn main() { let x = read_byte(1) }",
            "fn main() { let x = print(1) }", "fn main() { while 1 {} }",
            "fn main() { let x = 2\nlet x = 5 }", "fn main() { let x = 1 print(x) }",
            "fn main() { if true { let x = 1 } print(x) }", 'fn main() { let s = "oops }',
            "fn f() -> i32 {}\nfn main() {}", "fn main() { let x: u32 = 0 }",
            "fn main() { let x = 42_ }", "fn main() { let x = 1__2 }",
            "fn main() { let x = 1_.0 }", "fn main() { let x = 2_147_483_648 }",
            "fn main() { let const x = 1\nx = 2 }", "var const g: i32 = 1\nfn main() { g += 1 }",
            "fn main() { let const x = 1\nif true { x -= 1 } }",
            "var const a: i32[2] = 0\nfn main() {}", "var a: i32[2] = 0\nfn main() { a[0] += 1 }",
            "fn main() { let b = true\nb += 1 }", "fn main() { let s = \"a\"\ns += 1 }",
            "fn main() { missing += 1 }", "fn main() { let x = 1\nx && 1 }",
            "fn main() { let x = " + "(" * 150 + "1" + ")" * 150 + " }",
            "fn main() {}\x00", "// 🐱", " " * 262145,
        ]:
            with self.subTest(src=src[:80]):
                p = self.execute(self.stage3, (IMPORT + src).encode())
                self.assertEqual((p.returncode, p.stdout[:16]), (1, b""))
                self.assertRegex(p.stderr, rb"plekc-native line [1-9][0-9]* - .+\n")
