"""Refresh error examples with python3 tests/test_diagnostics.py --update."""

import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
PLEKC = Path(os.environ.get("PLEKC", ROOT / "plekc")).resolve()
DOCS = ROOT / "docs" / "diagnostics"
LEVELS = ("D0", "D1", "D2")


def check_error(source, level, code):
    p = subprocess.run(
        [PLEKC, "check", source, "--format=json", "--diagnostics=" + level],
        cwd=ROOT, text=True, capture_output=True, timeout=15,
    )
    if p.returncode != 1 or p.stdout:
        raise AssertionError((p.args, p.returncode, p.stdout, p.stderr))
    report = json.loads(p.stderr)
    if report["code"] != code:
        raise AssertionError((code, report))
    return report


def examples():
    for name, code in [("type-mismatch", "E0102"), ("overflow", "E0201")]:
        for level in LEVELS:
            path = DOCS / "examples" / f"{name}-{level}.json"
            yield path, level, check_error(f"examples/{name}.plek", level, code)


class DiagnosticExamples(unittest.TestCase):
    def test_examples_match_compiler(self):
        for path, _, report in examples():
            with self.subTest(example=path.name):
                self.assertEqual(json.loads(path.read_text(encoding="utf-8")), report)


class DiagnosticSchema(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        try:
            from jsonschema import Draft202012Validator
        except ImportError:
            raise unittest.SkipTest("Schema validation needs python3-jsonschema with Draft 2020-12")
        schema = json.loads((DOCS / "error.schema.json").read_text(encoding="utf-8"))
        Draft202012Validator.check_schema(schema)
        cls.schema = Draft202012Validator(schema)
        cls.levels = {
            level: Draft202012Validator({"$defs": schema["$defs"], "$ref": f"#/$defs/{level}"})
            for level in LEVELS
        }

    def test_levels_and_extensions(self):
        for path, level, report in examples():
            with self.subTest(example=path.name):
                self.schema.validate(report)
                self.levels[level].validate({**report, "future_field": True})
                for key in ("code", "error", "file", "line", "column"):
                    self.assertFalse(self.schema.is_valid({k: v for k, v in report.items() if k != key}))
                self.assertFalse(self.schema.is_valid({**report, "column": 0}))
                if level != "D0":
                    self.levels[level].validate({**report, "message": "Translated message"})
                    self.assertFalse(self.levels["D0"].is_valid(report))
                    if report["code"] == "E0102":
                        missing = report.copy()
                        del missing["received"]
                        self.assertFalse(self.schema.is_valid(missing))
                if level == "D2":
                    self.assertFalse(self.levels["D1"].is_valid(report))
                    report["sources"][0]["future_field"] = True
                    self.schema.validate(report)
                    report["sources"][0]["line"] = 0
                    self.assertFalse(self.schema.is_valid(report))

    def test_contract_locations(self):
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory) / "contract.plek"
            for clause, code, location in [
                ("requires n > 0", "E0401", "call"),
                ("ensures result > 0", "E0402", "return_site"),
            ]:
                source.write_text(f"#import from <st-bool> *\nfn f(n: i32) -> i32 {clause} {{ return 0 }}\n"
                                  "fn main() { let x = f(0) }\n", encoding="utf-8")
                for level in LEVELS:
                    with self.subTest(clause=clause, level=level):
                        report = check_error(source, level, code)
                        self.schema.validate(report)
                        self.levels[level].validate(report)
                        if level != "D0":
                            self.assertFalse(self.levels[level].is_valid({**report, "contract": ""}))
                        if level == "D2":
                            self.assertFalse(self.levels[level].is_valid({**report, location: {}}))
                            del report[location]
                            self.assertFalse(self.levels[level].is_valid(report))

    def test_arithmetic_details(self):
        maximum = 2**128 - 1
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory) / "arithmetic.plek"
            for statement, code, op in [
                (f"let x: u128 = {maximum} * {maximum}", "E0201", "*"),
                ("let x: u8 = 256", "E0201", "="),
                ("let x = 1 / 0", "E0202", "/"),
                ("let x = n % 0", "E0202", None),
                ("let x = " + "9" * 60, "E0201", None),
            ]:
                with self.subTest(statement=statement):
                    source.write_text(f"fn f(n: i32) {{ {statement} }}\nfn main() {{}}\n", encoding="utf-8")
                    report = check_error(source, "D2", code)
                    self.levels["D2"].validate(report)
                    self.assertEqual(report.get("operator"), op)
                    if op == "*":
                        self.assertEqual(report["result"], maximum**2)
                    if op:
                        self.assertFalse(self.schema.is_valid({**report, "operands": []}))
                        self.assertFalse(self.schema.is_valid({**report, "write_blocked": False}))


if __name__ == "__main__":
    if sys.argv[1:] == ["--update"]:
        for path, _, report in examples():
            path.parent.mkdir(exist_ok=True)
            path.write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    else:
        unittest.main()
