#!/usr/bin/python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Perspicio OS
"""Teste de integração: a shell num KWin de verdade, sem tela (kwin_wayland --virtual).

Uso (usuário comum, depois de compilar com o alvo "shelltool"):
    tests/integration/run.py <pasta de compilação>

Tudo roda num D-Bus próprio e em pastas temporárias. A verificação de permissões do KWin fica ligada:
se o arquivo .desktop da shell não a autorizar a ver as janelas, o teste falha.
Precisa de: kwin-wayland, python3-dbus, python3-gi. Com python3-dbusmock, há uma rede simulada; com
pipewire-pulse e wireplumber, uma saída de som. Sem eles, os botões de rede e de som não aparecem na barra.
"""
import importlib.util
import json
import os
import shutil
import signal
import subprocess
import sys
import tempfile
import time

if len(sys.argv) != 2:
    sys.exit(__doc__)
if os.geteuid() == 0:
    sys.exit("Rode como usuário comum: a shell recusa o administrador.")
if "PERSPICIO_TEST_ROOT" not in os.environ:
    # Primeira volta: prepara as pastas e reinicia dentro de um D-Bus próprio
    root = tempfile.mkdtemp(prefix="perspicio-shell-")
    env = {k: v for k, v in os.environ.items() if k in ("PATH", "LANG", "LD_LIBRARY_PATH", "QT_PLUGIN_PATH", "QML_IMPORT_PATH")}
    env.update(PERSPICIO_TEST_ROOT=root, HOME=root + "/home", XDG_RUNTIME_DIR=root + "/run", XDG_CONFIG_HOME=root + "/home/.config",
               XDG_DATA_HOME=root + "/home/.local/share", XDG_CACHE_HOME=root + "/home/.cache", XDG_CURRENT_DESKTOP="KDE",
               XDG_CONFIG_DIRS=root + "/xdg", XDG_DATA_DIRS="/usr/local/share:/usr/share", KDE_SESSION_VERSION="6", QT_NO_XDG_DESKTOP_PORTAL="1")
    for folder in ("home/.config", "home/.local/share/applications", "run", "xdg/menus"):
        os.makedirs(f"{root}/{folder}", mode=0o700)
    code = subprocess.call(["dbus-run-session", "--", sys.executable, os.path.abspath(__file__), os.path.abspath(sys.argv[1])], env=env)
    shutil.rmtree(root, ignore_errors=True)
    sys.exit(code)

import dbus
import dbus.service
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib

ROOT, BUILD = os.environ["PERSPICIO_TEST_ROOT"], sys.argv[1]
SHELL, TOOL = BUILD + "/perspicio-shell", BUILD + "/tests/shelltool"
APPS = os.environ["XDG_DATA_HOME"] + "/applications"
KEYS = {"esc": 1, "enter": 28, "meta": 125, "down": 108, **dict(zip("qwertyuiop", range(16, 26))),
        **dict(zip("asdfghjkl", range(30, 39))), **dict(zip("zxcvbnm", range(44, 51)))}

# O barramento do sistema também é o do teste: nada do computador interfere, nem é alterado
os.environ["DBUS_SYSTEM_BUS_ADDRESS"] = os.environ["DBUS_SESSION_BUS_ADDRESS"]
DBusGMainLoop(set_as_default=True)
bus = dbus.SessionBus()
context = GLib.MainContext.default()


class Reports(dbus.service.Object):
    last = None

    @dbus.service.method("org.perspicioos.Test", in_signature="s")
    def report(self, text):
        self.last = json.loads(text)


class Displays(dbus.service.Object):
    """O serviço de brilho do PowerDevil, com uma tela."""
    @dbus.service.method("org.freedesktop.DBus.Properties", in_signature="s", out_signature="a{sv}")
    def GetAll(self, _):
        return {"DisplaysDBusNames": dbus.Array(["display0"], signature="s")}


class Display(dbus.service.Object):
    brightness = 70

    @dbus.service.method("org.freedesktop.DBus.Properties", in_signature="s", out_signature="a{sv}")
    def GetAll(self, _):
        return {"Label": "Tela", "IsInternal": True, "MaxBrightness": dbus.Int32(100), "Brightness": dbus.Int32(self.brightness)}

    @dbus.service.method("org.kde.ScreenBrightness.Display", in_signature="iu")
    def SetBrightness(self, value, _):
        self.brightness = int(value)


name = dbus.service.BusName("org.perspicioos.Test", bus)
reports = Reports(bus, "/Test")
failures = []


def spin(seconds):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        while context.pending():
            context.iteration(False)
        time.sleep(0.01)


def entry(app, title, command, extra=""):
    with open(f"{APPS}/{app}.desktop", "w") as file:
        file.write(f"[Desktop Entry]\nType=Application\nName={title}\nExec={command}\n{extra}")


def windows():
    """Pergunta ao KWin, por um script dele, onde está cada janela."""
    path = ROOT + "/windows.js"
    with open(path, "w") as file:
        file.write("""
            const list = workspace.windowList().map(w => ({title: w.caption, app: String(w.resourceClass), x: w.frameGeometry.x,
                y: w.frameGeometry.y, w: w.frameGeometry.width, h: w.frameGeometry.height, active: w.active,
                minimized: w.minimized, pid: w.pid, hidden: w.hidden}));
            callDBus("org.perspicioos.Test", "/Test", "org.perspicioos.Test", "report", JSON.stringify(list));""")
    reports.last = None
    scripting = dbus.Interface(bus.get_object("org.kde.KWin", "/Scripting"), "org.kde.kwin.Scripting")
    number = scripting.loadScript(path, "perspicio-test", signature="ss")
    dbus.Interface(bus.get_object("org.kde.KWin", f"/Scripting/Script{number}"), "org.kde.kwin.Script").run()
    for _ in range(300):
        spin(0.01)
        if reports.last is not None:
            break
    scripting.unloadScript("perspicio-test")
    return [named(w) for w in (reports.last or []) if not w["hidden"]]


BAR, DOCK, EDGE, DESKTOP, OVERLAY, PANEL, POPUP, TIP = ("barra", "dock", "borda", "papel de parede", "sobreposição", "painel", "aviso",
                                                            "dica")


def named(w):
    """Superfícies layer-shell são reconhecidas pelas medidas; a sobreposição ativa pode ser lançador ou energia."""
    if w["title"] == "" and w["app"] == "perspicio-shell":
        size = round(w["w"]), round(w["h"])
        w["title"] = (BAR if size[1] == 28 else EDGE if size[1] == 1 else TIP if size[1] < 40 else DOCK if size[1] == 52 else (OVERLAY if w["active"] else DESKTOP) if size[0] >= 800 and size[1] >= 500
                      else POPUP if size[0] == 360 else PANEL)
    return w


def find(title):
    return [w for w in windows() if w["title"] == title]


def wait(condition, seconds=6):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        value = condition()
        if value:
            return value
        spin(0.1)
    return condition()


def check(what, ok, detail=""):
    print(("ok: " if ok else "FALHA: ") + what + ("" if ok else f"  {detail}"), flush=True)
    if not ok:
        failures.append(what)


def start(*command, **kwargs):
    return subprocess.Popen(command, start_new_session=True, **kwargs)


def stop(process):
    try:
        os.killpg(process.pid, signal.SIGTERM)
        process.wait(5)
    except (ProcessLookupError, subprocess.TimeoutExpired):
        process.kill()
        process.wait()


mouse = None


def pointer(*commands):
    mouse.stdin.write(" ".join(map(str, commands)) + "\n")
    mouse.stdin.flush()
    if mouse.stdout.readline() != "ok\n":
        sys.exit("O KWin não aceitou o mouse simulado.")


def press(*names):
    pointer(*[part for key in names for part in ("key", KEYS[key])])


def services():
    """Rede, som e brilho simulados, para os botões deles existirem. Devolve os processos e o que há."""
    global brightness_name, screens, screen
    screens, screen = Displays(bus, "/org/kde/ScreenBrightness"), Display(bus, "/org/kde/ScreenBrightness/display0")
    brightness_name = dbus.service.BusName("org.kde.ScreenBrightness", bus)
    running, there = [], ["brilho"]
    if importlib.util.find_spec("dbusmock"):
        running.append(start(sys.executable, "-m", "dbusmock", "--session", "--template", "networkmanager", stdout=subprocess.DEVNULL))
        if wait(lambda: bus.name_has_owner("org.freedesktop.NetworkManager"), 10):
            manager = dbus.Interface(bus.get_object("org.freedesktop.NetworkManager", "/org/freedesktop/NetworkManager"), "org.freedesktop.DBus.Mock")
            manager.AddWiFiDevice("wlan0", "wlan0", 100)
            there.append("rede")
    if all(map(shutil.which, ("pipewire", "wireplumber", "pipewire-pulse"))):
        for program in ("pipewire", "wireplumber", "pipewire-pulse"):
            running.append(start(program, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL))
        if wait(lambda: os.path.exists(os.environ["XDG_RUNTIME_DIR"] + "/pulse/native"), 10):
            there.append("som")
    return running, there


def shell_running():
    return bus.name_has_owner("org.perspicioos.Shell")


def desktop(outputs=1, width=1366, height=768):
    """Sobe o KWin e a shell; devolve os processos."""
    kwin_env = dict(os.environ, KWIN_COMPOSE="Q") if "PERSPICIO_TEST_GL" not in os.environ else dict(os.environ)
    kwin = start("kwin_wayland", "--virtual", "--no-lockscreen", "--socket", "perspicio-test", "--width", str(width), "--height", str(height),
                 "--output-count", str(outputs), env=kwin_env)
    if not wait(lambda: os.path.exists(os.environ["XDG_RUNTIME_DIR"] + "/perspicio-test") and bus.name_has_owner("org.kde.KWin"), 20):
        sys.exit("O KWin não abriu.")
    os.environ["WAYLAND_DISPLAY"] = "perspicio-test"
    log = open(ROOT + "/shell.log", "w")
    shell = start(SHELL, stderr=log)
    check("a shell abre e se registra no D-Bus", wait(shell_running, 15))
    global mouse
    mouse = start(TOOL, "input", stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    mouse.stdout.readline()
    spin(1.5)
    return kwin, shell


def close(kwin, shell):
    stop(mouse)
    stop(shell)
    stop(kwin)
    wait(lambda: not bus.name_has_owner("org.kde.KWin"))
    with open(ROOT + "/shell.log") as file:
        problems = [line for line in file if ".qml" in line or "Error" in line]
    check("nenhum aviso do QML", not problems, "".join(problems[:5]))


def box(w):
    return round(w["x"]), round(w["y"]), round(w["w"]), round(w["h"])


# ---------- Aplicativos de teste ----------
with open(ROOT + "/xdg/menus/applications.menu", "w") as menu:
    menu.write("<Menu><Name>Applications</Name><DefaultAppDirs/><Include><All/></Include></Menu>")
entry("org.perspicioos.shell", "Perspicio Shell", SHELL, "NoDisplay=true\nX-KDE-Wayland-Interfaces=org_kde_plasma_window_management\n")
# O KWin olha a primeira entrada que aponta para o executável, então todas declaram a interface
FAKE_INPUT = "X-KDE-Wayland-Interfaces=org_kde_kwin_fake_input\n"
entry("shelltool", "Ferramenta", TOOL, "NoDisplay=true\n" + FAKE_INPUT)
for letter in "ab":
    entry(f"teste.{letter}", f"Zebra {letter.upper()}", f"{TOOL} window teste.{letter} 'Janela {letter.upper()}'", FAKE_INPUT)
os.makedirs(os.environ["XDG_CONFIG_HOME"] + "/Perspicio")
with open(os.environ["XDG_CONFIG_HOME"] + "/Perspicio/Shell.conf", "w") as conf:
    conf.write("[dock]\npinned=teste.a.desktop, teste.b.desktop\n")

helpers, available = services()

# ---------- Um monitor, como o notebook de referência ----------
kwin, shell = desktop()
try:
    bars, docks = find(BAR), find(DOCK)
    check("a barra ocupa a largura toda, com 28 px", len(bars) == 1 and box(bars[0]) == (0, 0, 1366, 28), bars)
    check("o papel de parede cobre a tela", [box(w) for w in find(DESKTOP)] == [(0, 0, 1366, 768)])
    dock = docks[0] if docks else dict(x=0, y=0, w=0, h=0)
    check("a dock é centralizada e flutuante", len(docks) == 1 and abs(dock["x"] + dock["w"] / 2 - 683) <= 1
          and dock["y"] + dock["h"] == 758 and dock["w"] < 600, docks)

    # Cliques de verdade na barra. Pelo D-Bus, os painéis abriam mesmo quando a barra não respondia ao mouse.
    def panel():
        return [w for w in find(PANEL) + find(OVERLAY) if w["active"]]
    def panel_closed():
        return not find(PANEL) and not find(OVERLAY) and len(find(DESKTOP)) == 1
    pointer("move", 18, 14, "click")
    check("clicar no botão do lançador abre em tela cheia", wait(lambda: [box(w) for w in find(OVERLAY)] == [(0, 0, 1366, 768)]), find(OVERLAY))
    spin(0.5)
    check("e ele continua aberto", bool(find(OVERLAY)))
    pointer("click")
    check("clicar de novo o fecha e descarta a superfície", wait(lambda: not find(OVERLAY) and len(find(DESKTOP)) == 1))
    # Da direita para a esquerda, de 10 em 10 px: painéis normais presos à
    # barra, energia em sobreposição de tela cheia. Nenhum teste aciona as ações de energia.
    buttons = {}
    for x in range(1350, 1000, -10):
        pointer("move", x, 14, "click")
        if not wait(panel, 0.6):
            continue
        opened = box(panel()[0])
        buttons.setdefault(opened, x)
        pointer("move", 300, 500, "click")
        wait(panel_closed)
    expected = 3 + len(available)    # energia, avisos e relógio existem sempre
    check(f"cada um dos {expected} botões da direita abre o próprio painel ({', '.join(available)})", len(buttons) == expected, buttons)
    places = list(buttons.items())
    power_button_x = buttons.get((0, 0, 1366, 768))
    check("o botão de energia abre a sobreposição centralizada", power_button_x is not None, buttons)
    for place, x in places:
        pointer("move", x, 14, "click")
        opened = wait(lambda: [box(w) for w in panel()] == [place])
        spin(0.4)
        still = [box(w) for w in panel()] == [place]
        pointer("click")
        closed = wait(panel_closed)
        check(f"o botão em x={x} abre, mantém e fecha", opened and still and closed, (opened, still, closed))
    normal_places = [(place,x) for place,x in places if place != (0,0,1366,768)]
    pointer("move", normal_places[0][1], 14, "click")
    wait(lambda: [box(w) for w in panel()] == [normal_places[0][0]])
    pointer("move", normal_places[-1][1], 14, "click")
    check("clicar em outro botão normal troca de painel", wait(lambda: [box(w) for w in find(PANEL)] == [normal_places[-1][0]]), find(PANEL))
    pointer("move", 300, 500, "click")
    wait(panel_closed)
    (x, y, w, h), button = places[3]    # da direita: relógio, avisos, energia, brilho
    pointer("move", button, 14, "wheel", -1)
    check("a roda do mouse no botão de brilho muda o brilho", wait(lambda: screen.brightness != 70), screen.brightness)
    before = screen.brightness
    pointer("click")
    wait(panel)
    pointer("move", x + w * 0.45, y + h - 30, "click")
    check("e o controle do painel também", wait(lambda: screen.brightness < before - 10), (before, screen.brightness))
    pointer("move", 600, 14, "click")
    check("clicar na parte vazia da barra fecha", wait(panel_closed))
    pointer("move", places[0][1], 14, "press", "wait", 1200, "release")
    check("um clique demorado também vale", wait(panel))
    pointer("move", 300, 500, "click")
    wait(panel_closed)

    first = dock["x"] + 30, dock["y"] + dock["h"] / 2
    for i in range(2):    # a primeira dica de cada aplicativo já nascia no lugar errado
        pointer("move", first[0] + 48 * i, first[1])
        tip = wait(lambda: find(TIP))
        check(f"o nome do aplicativo {i + 1} aparece na dica, logo acima dele", tip and abs(tip[0]["x"] + tip[0]["w"] / 2 - first[0] - 48 * i) <= 2
              and dock["y"] - 20 < tip[0]["y"] + tip[0]["h"] <= dock["y"], tip)
        pointer("move", 700, 300)
        wait(lambda: not find(TIP))
    pointer("move", *first, "click")
    check("clicar num aplicativo fixado o abre", wait(lambda: find("Janela A")))
    check("a janela abre abaixo da barra", all(w["y"] >= 28 for w in find("Janela A")))
    spin(0.5)
    pointer("move", *first, "click")
    check("clicar de novo minimiza", wait(lambda: any(w["minimized"] for w in windows() if w["title"] == "Janela A")))
    pointer("move", *first, "click")
    check("e clicar outra vez traz de volta", wait(lambda: any(w["active"] and not w["minimized"] for w in windows() if w["title"] == "Janela A")))

    extra = start(TOOL, "window", "sem.registro", "Sem registro")
    check("um aplicativo aberto aparece na dock", wait(lambda: any(w["w"] == dock["w"] + 48 for w in find(DOCK))))
    stop(extra)
    check("e sai dela ao fechar", wait(lambda: any(w["w"] == dock["w"] for w in find(DOCK))))

    y = dock["y"] + 26
    pointer("move", dock["x"] + 30, y, "press", *[part for x in range(32, 90, 6) for part in ("move", dock["x"] + x, y)], "release")
    def pinned():
        with open(os.environ["XDG_CONFIG_HOME"] + "/Perspicio/Shell.conf") as conf:
            return conf.read()
    check("arrastar muda a ordem, e ela é guardada", wait(lambda: "pinned=teste.b.desktop, teste.a.desktop" in pinned()), pinned())
    pointer("move", dock["x"] + 78, y, "press", *[part for x in range(76, 14, -6) for part in ("move", dock["x"] + x, y)], "release")
    wait(lambda: "pinned=teste.a.desktop, teste.b.desktop" in pinned())

    pointer("move", 700, 300)
    full = start(TOOL, "window", "teste.b", "Maximizada", "maximized")
    check("a janela maximizada respeita a barra", wait(lambda: [box(w) for w in find("Maximizada")] == [(0, 28, 1366, 740)]), find("Maximizada"))
    check("a dock se esconde", wait(lambda: not find(DOCK)))
    if power_button_x is not None:
        pointer("move", power_button_x, 14, "click")
        check("energia cobre a tela sem alterar área útil da janela maximizada", wait(lambda: [box(w) for w in find(OVERLAY)] == [(0,0,1366,768)]
              and [box(w) for w in find("Maximizada")] == [(0,28,1366,740)]))
        press("esc")
        check("Esc fecha energia sem executar ação", wait(panel_closed))
    press("meta")
    check("o lançador cobre a tela mesmo com janela maximizada", wait(lambda: [box(w) for w in find(OVERLAY)] == [(0, 0, 1366, 768)]))
    check("abrir o lançador não altera a área útil", [box(w) for w in find("Maximizada")] == [(0, 28, 1366, 740)])
    press("meta")
    check("Meta fecha o lançador, sem alterar a janela maximizada", wait(lambda: not find(OVERLAY)
          and len(find(DESKTOP)) == 1 and [box(w) for w in find("Maximizada")] == [(0, 28, 1366, 740)]))
    pointer("move", 683, 700, "move", 683, 767, "wait", 400)
    check("e volta quando o mouse encosta na borda", wait(lambda: find(DOCK), 2))
    spin(1.5)
    check("fica enquanto ele está na borda", bool(find(DOCK)))
    pointer("move", 683, 735, "wait", 1800)
    check("fica enquanto o mouse está nela", bool(find(DOCK)))
    pointer("move", 683, 300)
    check("e some de novo quando ele sai", wait(lambda: not find(DOCK), 4))
    stop(full)
    check("sem nada por cima, a dock volta", wait(lambda: find(DOCK)))

    full = start(TOOL, "window", "teste.b", "Tela cheia", "fullscreen")
    check("a tela cheia cobre a barra", wait(lambda: [box(w) for w in find("Tela cheia")] == [(0, 0, 1366, 768)]))
    spin(0.5)
    pointer("move", 683, 700, "move", 683, 767, "wait", 500)
    check("e a dock não aparece por cima dela", not find(DOCK))
    stop(full)
    pointer("move", 700, 300)
    wait(lambda: find(DOCK))

    press("meta")
    check("a tecla Meta abre o lançador", wait(lambda: find(OVERLAY)))
    check("tela inteira, sem reduzir a área das janelas", [box(w) for w in find(OVERLAY)] == [(0, 0, 1366, 768)], find(OVERLAY))
    check("já com o teclado", wait(lambda: any(w["active"] for w in find(OVERLAY))))
    press(*"zebra", "down", "esc")
    check("Esc limpa a pesquisa sem fechar", bool(find(OVERLAY)))
    before = len(find("Janela B"))
    press("z", "e", "b", "r", "a")
    pointer("key", 57)    # espaço
    press("b", "enter")
    check("pesquisar e apertar Enter abre o aplicativo", wait(lambda: len(find("Janela B")) > before))
    check("e fecha o lançador", wait(lambda: not find(OVERLAY)))

    control = dbus.Interface(bus.get_object("org.perspicioos.Shell", "/Shell"), "org.perspicioos.Shell")
    for panel in ("sound", "network", "notifications", "power", "calendar", "brightness"):
        control.toggle(panel)
        if panel == "power":
            check("energia abre sobre todo o monitor pelo D-Bus", wait(lambda: [box(w) for w in find(OVERLAY)] == [(0,0,1366,768)]), find(OVERLAY))
            press("esc")
            check("Esc descarta a janela de energia", wait(panel_closed))
        else:
            opened = wait(lambda: [w for w in find(PANEL) if w["active"]])
            check(f"o painel {panel} abre abaixo da barra, um por vez", bool(opened) and len(find(PANEL)) == 1 and opened[0]["y"] == 34
                  and opened[0]["x"] + opened[0]["w"] == 1360, find(PANEL))
    pointer("move", 300, 500, "click")
    check("clicar fora fecha o painel", wait(panel_closed))

    notifications = dbus.Interface(bus.get_object("org.freedesktop.Notifications", "/org/freedesktop/Notifications"), "org.freedesktop.Notifications")
    active = [w["title"] for w in windows() if w["active"]]
    for i in range(3):
        notifications.Notify("Teste", 0, "", f"Aviso {i}", "Texto " * (1 + 20 * i), [], {}, 2000)
    popups = wait(lambda: len(find(POPUP)) == 3 and find(POPUP))
    spin(0.5)
    popups = sorted(find(POPUP), key=lambda w: w["y"])
    check("três avisos aparecem empilhados, sem se cobrir", len(popups) == 3
          and all(a["y"] + a["h"] <= b["y"] for a, b in zip(popups, popups[1:])), popups)
    check("sem tirar o foco da janela em uso", [w["title"] for w in windows() if w["active"]] == active)
    check("e somem sozinhos", wait(lambda: not find(POPUP)))
finally:
    close(kwin, shell)

# ---------- Dois monitores e escala ----------
kwin, shell = desktop(outputs=2)
try:
    check("uma barra em cada monitor", sorted(box(w) for w in find(BAR)) == [(0, 0, 1366, 28), (1366, 0, 1366, 28)], find(BAR))
    check("uma dock em cada monitor", len(find(DOCK)) == 2)
    full = start(TOOL, "window", "teste.b", "Maximizada", "maximized")
    check("a dock só se esconde no monitor da janela", wait(lambda: len(find(DOCK)) == 1), find(DOCK))
    stop(full)
    # Pelo meio da tela e com folga: o KWin segura o ponteiro nos cantos e na borda entre dois monitores
    pointer("move", 1300, 400, "move", 2000, 400, "move", 1366 + 18, 14, "click")
    check("o botão do segundo monitor abre o lançador em tela cheia nele", wait(lambda: [box(w) for w in find(OVERLAY)] == [(1366, 0, 1366, 768)]), find(OVERLAY))
    pointer("click")
    check("e o fecha, deixando só os fundos dos dois monitores", wait(lambda: not find(OVERLAY) and len(find(DESKTOP)) == 2))
    if power_button_x is not None:
        pointer("move", 1366 + power_button_x, 14, "click")
        check("energia abre no segundo monitor", wait(lambda: [box(w) for w in find(OVERLAY)] == [(1366,0,1366,768)]), find(OVERLAY))
        press("esc")
        check("e fecha sem executar ação", wait(lambda: not find(OVERLAY) and len(find(DESKTOP)) == 2))
finally:
    close(kwin, shell)

if shutil.which("kscreen-doctor"):
    kwin, shell = desktop(width=1920, height=1080)
    try:
        # Como nas configurações de tela: a escala muda com a shell aberta
        subprocess.run(["kscreen-doctor", "output.1.scale.1.5"], stdout=subprocess.DEVNULL, timeout=20)
        check("com escala de 150%, a barra continua inteira", wait(lambda: [box(w) for w in find(BAR)] == [(0, 0, 1280, 28)]), find(BAR))
        check("e a dock centralizada", wait(lambda: find(DOCK) and all(abs(w["x"] + w["w"] / 2 - 640) <= 1 and w["y"] + w["h"] == 710
                                                                       for w in find(DOCK))), find(DOCK))
        pointer("move", 18, 14, "click")
        check("o lançador acompanha a escala de 150%", wait(lambda: [box(w) for w in find(OVERLAY)] == [(0, 0, 1280, 720)]), find(OVERLAY))
        press("esc")
        check("Esc fecha o lançador", wait(lambda: not find(OVERLAY) and len(find(DESKTOP)) == 1))
    finally:
        close(kwin, shell)
else:
    print("pulado: escala (falta o kscreen-doctor, do pacote libkscreen-bin)")

for process in helpers:
    stop(process)
print(f"\n{len(failures)} falha(s)" if failures else "\nTudo certo.")
sys.exit(1 if failures else 0)
