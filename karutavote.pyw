import base64
import configparser
import ctypes
import lzma
import shutil
import time



import os
import subprocess
import sys

# If launched as a .py file, rename self to .pyw, relaunch with pythonw.exe, and exit immediately
if sys.platform == "win32" and __file__.lower().endswith(".py"):
    current_path = os.path.abspath(__file__)
    pyw_path = current_path[:-3] + ".pyw"

    try:
        os.replace(current_path, pyw_path)
    except Exception:
        # Fallback if replace fails for any reason
        pyw_path = current_path

    if pyw_path.lower().endswith(".pyw"):
        py_dir = os.path.dirname(sys.executable)
        pythonw = os.path.join(py_dir, "pythonw.exe")
        if not os.path.exists(pythonw):
            pythonw = sys.executable

        # 0x00000008 = DETACHED_PROCESS, 0x08000000 = CREATE_NO_WINDOW
        subprocess.Popen(
            [pythonw, pyw_path, *sys.argv[1:]],
            creationflags=0x00000008 | 0x08000000,
            close_fds=True,
        )
        sys.exit(0)





# Force-hide the console window on Windows even if launched with python.exe
if sys.platform == "win32":
    hwnd = ctypes.windll.kernel32.GetConsoleWindow()
    if hwnd:
        ctypes.windll.user32.ShowWindow(hwnd, 0)

# Auto-install pywebview if missing
try:
    import webview
except ImportError:
    try:
        creation_flags = subprocess.CREATE_NO_WINDOW if sys.platform == "win32" else 0
        subprocess.check_call(
            [sys.executable, "-m", "pip", "install", "pywebview"],
            creationflags=creation_flags,
        )
        import webview
    except Exception as e:
        if sys.platform == "win32":
            ctypes.windll.user32.MessageBoxW(
                0,
                f"Failed to automatically install 'pywebview'.\n\nError: {e}\n\nPlease run 'pip install pywebview' manually.",
                "Karuta Vote - Missing Dependency",
                0x10,
            )
        sys.exit(1)

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
SESSION_DIR = os.path.join(SCRIPT_DIR, "session_data")
CONFIG_FILE = os.path.join(SCRIPT_DIR, "config.txt")
ICON_FILE = os.path.join(SCRIPT_DIR, "karuta.ico")




# Paste your LZMA + Base85 encoded icon string inside the triple quotes below:
ICON_B85_DATA = """

{Wp48S^xk9=GL@E0stWa8~^|S5YJf50Rj8~0096206;(h0000W0OtV!02TlM0EtjeM-2)Z3IG5A4M|8uQUCw|KmY&$Kmr2*007qqnN0uy01Qw}R7DyVAoVzFU?4c1DonsY^Kk$G00eYWPE-H?|Nm_$MtJ}L0ftFLK~#90?UK7o13?hRzndI-rV1irp+>>NR}ml4M(~Q*rI3(_c2^3bHU?6KOJ}2vjW&`}ND5mkFQt|dMTKBv6CWT%h#~P-=Jt|!`3o!@mYvxjGvDqE3;f$}QzlKoempZdj$5y`x|IX4bHh6YU-E*`2VQL77g2z44_*K?DjE#-n{r+DT%JJ$E-UzwaR%m8F2d(AO0R2xid0=z_=B08F9sDOAqh@aDz_#;)YLo<z`qBmqBn;ygV|tabYfal?I)RF?p`e>z@j1{3IJ9^{mdJraa({;am4<MJ^^O_8Jsc*(4h{}fl5RFU|>+yMAZZah2@m$6p)vsFu<-G^ejOLDRwHT=G;OSxC4=e0)H0Rh>briU#{WKgyIzVV#DQ{$UC`iYvrUHHbH&K4O}pkmV*XV>E7m}-i+#Ib57)XtrJ{#g0R&AN;+&0;5othAM)wN$^q)<?F_N-?iE$G4M2{{)hOwJ;SuF=c7Sg0J6dhFKu@+^{1@y83x8m45<d@b00000NkvXXu0mjf00000_?YC^E_~1500ET*{R031&V@7$vBYQl0ssI200dcD


"""


KARUTA_VOTE_URL = "https://top.gg/bot/646937666251915264/vote"




DEFAULT_CONFIG = f"""[Settings]
title = Karuta Vote
url = {KARUTA_VOTE_URL}
width = 300
height = 300
scroll_y = 80
always_on_top = false
create_desktop_shortcut = true
create_start_menu_shortcut = true
"""

def load_settings():
    if not os.path.exists(CONFIG_FILE):
        with open(CONFIG_FILE, "w", encoding="utf-8") as f:
            f.write(DEFAULT_CONFIG)

    config = configparser.ConfigParser()
    config.read(CONFIG_FILE, encoding="utf-8")
    sec = config["Settings"] if "Settings" in config else {}

    def safe_int(key, default):
        try:
            return int(sec.get(key, default))
        except (ValueError, TypeError):
            return default

    return {
        "title": sec.get("title", "Karuta Vote").strip() or "Karuta Vote",
        "url": sec.get("url", KARUTA_VOTE_URL).strip() or KARUTA_VOTE_URL,
        "width": safe_int("width", 300),
        "height": safe_int("height", 300),
        "scroll_y": safe_int("scroll_y", 80),
        "on_top": sec.get("always_on_top", "false").strip().lower() == "true",
        "desktop_shortcut": sec.get("create_desktop_shortcut", "true").strip().lower() == "true",
        "start_menu_shortcut": sec.get("create_start_menu_shortcut", "true").strip().lower() == "true",
    }

def extract_embedded_icon():
    if os.path.exists(ICON_FILE):
        return True
    cleaned_data = "".join(ICON_B85_DATA.split())
    if not cleaned_data or "PASTE_YOUR" in cleaned_data:
        return False
    try:
        raw_ico = lzma.decompress(base64.b85decode(cleaned_data.encode("ascii")))
        with open(ICON_FILE, "wb") as f:
            f.write(raw_ico)
        return True
    except Exception:
        return False









def _get_win_folder(csidl):
    buf = ctypes.create_unicode_buffer(260)
    # 0x0010 = CSIDL_DESKTOPDIRECTORY, 0x0002 = CSIDL_PROGRAMS (Start Menu)
    if ctypes.windll.shell32.SHGetFolderPathW(None, csidl, None, 0, buf) == 0:
        return buf.value
    return None

def create_shortcuts(make_desktop, make_start_menu):
    if sys.platform != "win32" or (not make_desktop and not make_start_menu):
        return

    has_icon = extract_embedded_icon()
    py_dir = os.path.dirname(sys.executable)
    pythonw = os.path.join(py_dir, "pythonw.exe")
    if not os.path.exists(pythonw):
        pythonw = sys.executable

    target_script = os.path.abspath(__file__)
    temp_lnk = os.path.join(SCRIPT_DIR, "temp_karuta_vote.lnk")

    # 1. Build the shortcut locally inside SCRIPT_DIR first
    ps_make = (
        f'$ws = New-Object -ComObject WScript.Shell; '
        f'$s = $ws.CreateShortcut("{temp_lnk}"); '
        f'$s.TargetPath = "{pythonw}"; '
        f'$s.Arguments = \'"{target_script}"\'; '
        f'$s.WorkingDirectory = "{SCRIPT_DIR}"; '
        f'$s.Description = "Karuta Top.gg Vote"; '
    )
    if has_icon:
        ps_make += f'$s.IconLocation = "{ICON_FILE}"; '
    ps_make += '$s.Save()'

    try:
        subprocess.run(
            ["powershell", "-NoProfile", "-Command", ps_make],
            creationflags=subprocess.CREATE_NO_WINDOW,
            check=True,
        )
    except Exception:
        return

    if not os.path.exists(temp_lnk):
        return

    # 2. Copy & rename into Desktop (0x0010) and Start Menu Programs (0x0002) using native UTF-16
    targets = []
    if make_desktop:
        desktop = _get_win_folder(0x0010)
        if desktop:
            targets.append(desktop)
    if make_start_menu:
        programs = _get_win_folder(0x0002)
        if programs:
            targets.append(programs)

    for folder in targets:
        old_plain = os.path.join(folder, "vote.lnk")
        if os.path.exists(old_plain):
            try:
                os.remove(old_plain)
            except Exception:
                pass

        final_lnk = os.path.join(folder, "\u2044 vote.lnk")
        try:
            shutil.copy2(temp_lnk, final_lnk)
        except Exception:
            pass

    try:
        os.remove(temp_lnk)
    except Exception:
        pass







def cleanup_webview_cache():
    eb_root = os.path.join(SESSION_DIR, "EBWebView")
    if not os.path.exists(eb_root):
        return

    # Give msedgewebview2.exe a brief moment to release file handles after window close
    time.sleep(0.5)

    default_profile = os.path.join(eb_root, "Default")
    bloat_dirs = [
        os.path.join(default_profile, "Cache"),
        os.path.join(default_profile, "Code Cache"),
        os.path.join(default_profile, "GPUCache"),
        os.path.join(default_profile, "DawnGraphiteCache"),
        os.path.join(default_profile, "DawnWebGPUCache"),
        os.path.join(eb_root, "GrShaderCache"),
        os.path.join(eb_root, "ShaderCache"),
    ]

    for folder in bloat_dirs:
        if os.path.exists(folder):
            for _ in range(3):
                shutil.rmtree(folder, ignore_errors=True)
                if not os.path.exists(folder):
                    break
                time.sleep(0.3)

def on_loaded(window, scroll_y):
    js_code = f"""
    (() => {{
        if (!window.location.href.includes('top.gg')) return;
        setTimeout(() => {{
            window.scrollTo({{ top: {scroll_y}, left: 0, behavior: 'instant' }});
        }}, 600);
    }})();
    """
    try:
        window.evaluate_js(js_code)
    except Exception:
        pass

if __name__ == "__main__":
    settings = load_settings()
    create_shortcuts(
        settings["desktop_shortcut"],
        settings["start_menu_shortcut"],
    )

    window = webview.create_window(
        title=settings["title"],
        url=settings["url"],
        width=settings["width"],
        height=settings["height"],
        resizable=True,
        on_top=settings["on_top"],
    )

    window.events.loaded += lambda: on_loaded(window, settings["scroll_y"])
    webview.start(private_mode=False, storage_path=SESSION_DIR)
    cleanup_webview_cache()
