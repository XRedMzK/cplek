"""Integration tests for the Linux x86-64 bootstrap backend."""

import json
import os
from pathlib import Path
import platform
import struct
import subprocess
import tempfile
import textwrap
import unittest


ROOT = Path(__file__).resolve().parents[1]
PLEKC = Path(os.environ.get("PLEKC", ROOT / "plekc")).resolve()
LINUX_X64 = platform.system() == "Linux" and platform.machine() == "x86_64"
NO_TOOLS = dict(os.environ, PATH="/nonexistent")


def check_elf(test, image):
    test.assertEqual(image[:7], b"\x7fELF\x02\x01\x01")
    test.assertEqual(struct.unpack_from("<HH", image, 16), (2, 62))
    entry, table = struct.unpack_from("<QQ", image, 24)
    size, count = struct.unpack_from("<HH", image, 54)
    segments = [struct.unpack_from("<IIQQQQQQ", image, table + n * size) for n in range(count)]
    test.assertEqual([(s[0], s[1]) for s in segments], [(1, 5), (1, 6)])
    text, data = segments
    test.assertTrue(text[2] == 0 and text[5] == text[6] == len(image))
    test.assertTrue(text[3] <= entry < text[3] + text[6] <= data[3])
    test.assertTrue(data[5] == 0 and data[6] > 0)


SAMPLE = """\
    #import from [standard] *
    var values: i32[2] = 0
    var tick: i32 = 0

    fn main() {
        let i = 0
        while i < 2 {
            values[i] = combine(next(), next())
            print(values[i])
            i = i + 1
        }
        print(factorial(5))
        print(-values[0] / 5)
        print(-values[0] % 5)
        let text = "abc"
        print(str_len(text))
        print(code_at(text, 2))
        let byte = read_byte()
        while byte != -1 {
            write_byte(byte)
            byte = read_byte()
        }
        write_error_byte(33)
        exit_process(7)
    }
    fn combine(a: i32, b: i32) -> i32 { return a * 10 + b }
    fn next() -> i32 {
        tick = tick + 1
        return tick
    }
    fn factorial(n: i32) -> i32 {
        if n <= 1 { return 1 } else { return n * factorial(n - 1) }
    }
"""
INPUT = bytes(range(256))
EXPECTED = (7, b"12\n34\n120\n-2\n-2\n3\n99\n" + INPUT, b"!")


@unittest.skipUnless(LINUX_X64, "native programs target Linux x86-64")
class NativeTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(prefix="C Plek ELF ")
        self.addCleanup(temp.cleanup)
        self.directory = Path(temp.name)
        self.source = self.directory / 'test "ELF".plek'
        self.binary = self.directory / "program"

    def compiler(self, src, *options, data=b"", build=False):
        self.source.write_text(textwrap.dedent(src), encoding="utf-8")
        args = ["build", self.source, "-o", self.binary] if build else ["run", self.source]
        p = subprocess.run([PLEKC, *args, *options], env=NO_TOOLS if "--backend=c" not in options else None,
                           capture_output=True, input=data, timeout=10)
        return p.returncode, p.stdout, p.stderr

    def test_native_elf(self):
        for backend in ("native", "c"):
            self.assertEqual(self.compiler(SAMPLE, "--backend=" + backend, data=INPUT), EXPECTED)
        self.assertEqual(self.compiler(SAMPLE, "--backend=native", build=True)[0], 0)
        first = self.binary.read_bytes()
        check_elf(self, first)
        self.assertEqual(self.compiler(SAMPLE, "--backend=native", build=True)[0], 0)
        self.assertEqual(self.binary.read_bytes(), first)
        self.assertTrue(os.access(self.binary, os.X_OK))

    def test_native_arithmetic_and_strings(self):
        src = """
            #import from [standard] *
            fn main() {
                let x = minval()
                print(x)
                print(x % -1)
                print(0)
                print(2147483647)
                if valid(x) == true { print(code_at("Ж🎉", 1)) }
                if x < 0 { print(str_len("а🐱")) }
            }
            fn minval() -> i32 { return -2147483648 }
            fn valid(x: i32) -> bool { return x < 1 }
        """
        self.assertEqual(self.compiler(src, "--backend=native"),
                         (0, b"-2147483648\n0\n0\n2147483647\n127881\n2\n", b""))

    def test_native_traps(self):
        for expr, code in [
            ("-x", "E0201"), ("x / -1", "E0201"), ("x * 2", "E0201"),
            ("x - 1", "E0201"), ("x + -1", "E0201"), ("1 / (x - x)", "E0202"),
            ("a[x]", "E0204"), ('code_at("", 0)', "E0204")
        ]:
            with self.subTest(expr=expr):
                src = f"""\
                    #import from [standard] *
                    var a: i32[1] = 0
                    var x: i32 = -2147483648
                    fn main() {{ print({expr}) }}
                """
                self.assertEqual(self.compiler(src, "--backend=native"), (1, b"", (code+"\n").encode()))
                status, out, err = self.compiler(src, "--backend=native", "--format=json")
                self.assertEqual((status, out), (1, b""))
                report = json.loads(err)
                self.assertEqual((report["code"], report["file"], report["line"]), (code, str(self.source), 4))
        self.assertEqual(self.compiler("""
            #import from [standard] *
            var a: i32[1] = 0
            fn index() -> i32 {
                print(1)
                return 1
            }
            fn main() { a[index()] = index() }
        """, "--backend=native"), (1, b"1\n", b"E0204\n"))

    def test_native_rejects_unsupported_programs(self):
        self.binary.write_bytes(b"old")
        for stmt in ("let x: u32 = 1", "print(1.0)", "print(true)", 'print("x")',
                     "print(wrapping_add(1, 2))", "let x = u32(4)"):
            src = "#import from [standard] *\nfn main() { " + stmt + " }"
            status, out, err = self.compiler(src, "--backend=native", "--format=json", build=True)
            self.assertEqual((status, out, json.loads(err)["code"]), (1, b"", "E0305"))
            self.assertEqual(self.binary.read_bytes(), b"old")
        src = "#import from [standard] *\nfn main() requires true {}"
        self.assertEqual(self.compiler(src, "--backend=native")[0], 1)
        self.assertEqual(self.compiler("fn main() {}", "--backend=native", "--emit=c", build=True)[0], 2)
