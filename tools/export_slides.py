"""將互動展示網頁的簡報輸出成 PDF，作為講義或現場備用。

用法：python tools/export_slides.py（先執行 build_web.py）
以電腦上的 Edge 或 Chrome 輸出 web/slides.pdf 與 web/slides.en.pdf，不需要網路。
"""
import os
import shutil
import subprocess
import tempfile
import time
from pathlib import Path

WEB = Path(__file__).resolve().parent.parent / "web"
OUTPUTS = {"zh": WEB / "slides.pdf", "en": WEB / "slides.en.pdf"}
TIMEOUT = 60


def find_browser():
    folders = [os.environ.get(name) for name in ("ProgramFiles(x86)", "ProgramFiles", "LocalAppData")]
    for program in ("Microsoft/Edge/Application/msedge.exe", "Google/Chrome/Application/chrome.exe"):
        for folder in filter(None, folders):
            if (Path(folder) / program).exists():
                return str(Path(folder) / program)
    for name in ("google-chrome", "chromium", "microsoft-edge"):
        if shutil.which(name):
            return shutil.which(name)
    raise SystemExit("找不到 Edge 或 Chrome")


def finished(path):
    return path.exists() and path.read_bytes()[-1024:].rstrip().endswith(b"%%EOF")


def main():
    browser = find_browser()
    page = (WEB / "index.html").as_uri()
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as folder:
        made = {language: Path(folder) / f"{language}.pdf" for language in OUTPUTS}
        for language, path in made.items():
            subprocess.Popen([
                browser, "--headless=new", "--disable-gpu", "--no-first-run",
                "--no-pdf-header-footer", "--window-size=1400,900",
                f"--user-data-dir={Path(folder) / language}", f"--print-to-pdf={path}",
                f"{page}?handout&lang={language}",
            ], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        # 瀏覽器的啟動程式可能提早結束，因此以檔案是否寫完來判斷
        deadline = time.monotonic() + TIMEOUT
        while not all(map(finished, made.values())):
            if time.monotonic() > deadline:
                raise SystemExit("輸出逾時，原有的 PDF 未更動")
            time.sleep(0.3)
        for language, path in made.items():
            shutil.copyfile(path, OUTPUTS[language])
            print(f"已輸出 {OUTPUTS[language]}（{path.stat().st_size / 1024:.0f} KB）")


if __name__ == "__main__":
    main()
