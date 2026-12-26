import py_compile
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
LOGIC = ROOT / "mobile" / "overlay" / "TMessagesProj" / "src" / "main" / "java" / "org" / "telegram" / "avntg" / "AvnTgLogic.java"
TEST = ROOT / "mobile" / "tests" / "AvnTgMobileLogicTest.java"
APPLY = ROOT / "mobile" / "scripts" / "apply_avntg.py"


def main():
    print("=== 1. Python syntax check ===")
    py_compile.compile(str(APPLY), doraise=True)
    print("[OK] apply_avntg.py syntax valid")

    print("=== 2. Compile & run AvnTgMobileLogicTest (JDK 17) ===")
    with tempfile.TemporaryDirectory() as tmp:
        subprocess.run(
            ["javac", "--release", "17", "-encoding", "UTF-8", "-d", tmp, str(LOGIC), str(TEST)],
            check=True,
        )
        subprocess.run(["java", "-cp", tmp, "AvnTgMobileLogicTest"], check=True)

    print("=== 3. Remote anchor verification on pinned Telegram-Android commit ===")
    subprocess.run([sys.executable, str(APPLY), "--check-anchors-remote"], check=True)
    print("ALL MOBILE OVERLAY CHECKS PASSED.")


if __name__ == "__main__":
    main()
