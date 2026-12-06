import base64
import contextlib
import io
import socket
import hashlib
import http.client
import json
import os
import re
import shutil
import subprocess
import struct
import sys
import tempfile
import threading
import time
import unittest
import urllib.error
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))

import aiplaysall_agent as agent  # noqa: E402

GAME = "com.nianticlabs.pokemongo"
FAKE = os.path.join(os.path.dirname(HERE), "fake_adb.py")
FAKE_VIDEO = os.path.join(os.path.dirname(HERE), "fake_video.py")
FAKE_SYSTEMCTL = os.path.join(os.path.dirname(HERE), "fake_systemctl.py")

#  A gamebot.py for the tests: `gamebot.py chapter <key>` writes the line a real test ends with.
FAKE_GAMEBOT = r"""
import os, signal, sys, time
home = os.path.dirname(os.path.abspath(__file__))
key = sys.argv[2] if len(sys.argv) > 2 and sys.argv[1] == "chapter" else ""
def say(text):
    with open(os.path.join(home, "spin.log"), "a", encoding="utf-8") as handle:
        handle.write(time.strftime("%Y-%m-%d %H:%M:%S") + "  " + text + "\n")
with open(os.path.join(home, "test-calls"), "a", encoding="utf-8") as handle:
    handle.write(" ".join(sys.argv[1:]) + "\n")
if os.environ.get("FAKE_TEST_CRASH"):
    sys.stderr.write("Traceback: no module named cv2\n")
    sys.exit(3)
if os.environ.get("FAKE_TEST_HANG"):
    def stopped(*_):
        say("TEST " + key + ": done - stopped")
        sys.exit(0)
    signal.signal(signal.SIGTERM, stopped)
    say("TEST " + key + ": begins")
    while True:
        time.sleep(0.05)
say("TEST " + key + ": done - all fine")
"""


class Running:
    """The agent on a free port, with the fake adb; `calls()` is what the fake adb was asked."""

    def __init__(self, fail=False, bot=None):
        self.folder = tempfile.TemporaryDirectory()
        self.log = os.path.join(self.folder.name, "adb.log")
        os.environ["FAKE_ADB_LOG"] = self.log
        if fail:
            os.environ["FAKE_ADB_FAIL"] = "1"
        else:
            os.environ.pop("FAKE_ADB_FAIL", None)
        self.token = agent.read_or_make_token(os.path.join(self.folder.name, "token"))
        adb = agent.Adb([sys.executable, FAKE])
        adb.session = agent.ShellSession(adb)
        #  The live picture comes from a program that is not a phone either.
        self.video_log = os.path.join(self.folder.name, "video.log")
        os.environ["FAKE_VIDEO_LOG"] = self.video_log
        video = agent.VideoPipeline(adb, None, [sys.executable, FAKE_VIDEO], retry_delay=0.05, idle_seconds=0.3)
        self.phone = agent.Phone(adb, None, video, bot)
        self.models = os.path.join(self.folder.name, "models")
        self.server = agent.make_server(self.phone, self.token, "127.0.0.1", 0, models=(self.models,))
        self.port = self.server.server_address[1]
        self.thread = threading.Thread(target=self.server.serve_forever, daemon=True)
        self.thread.start()

    def close(self):
        self.server.shutdown()
        self.server.server_close()
        self.phone.video._idle_now()
        self.phone._end_launch()
        self.phone.adb.session.close()
        os.environ.pop("FAKE_ADB_LOG", None)
        os.environ.pop("FAKE_ADB_FAIL", None)
        for name in ("FAKE_VIDEO_LOG", "FAKE_VIDEO_FRAMES", "FAKE_VIDEO_FAIL", "FAKE_VIDEO_DELAY"):
            os.environ.pop(name, None)
        self.folder.cleanup()

    def video_starts(self):
        try:
            with open(self.video_log, encoding="utf-8") as handle:
                return len(handle.readlines())
        except OSError:
            return 0

    def watch(self, query="", token=""):
        """The live picture: a connection that gives the pictures one after the other."""
        connection = http.client.HTTPConnection("127.0.0.1", self.port, timeout=15)
        headers = {} if token is None else {"Authorization": "Bearer " + (self.token if token == "" else token)}
        connection.request("GET", "/v1/video" + query, headers=headers)
        return Watching(connection, connection.getresponse())

    def calls(self):
        try:
            with open(self.log, encoding="utf-8") as handle:
                return [line.rstrip("\n") for line in handle]
        except OSError:
            return []

    def ask(self, method, path, body=None, token="", raw=None):
        data = raw if raw is not None else (json.dumps(body).encode() if body is not None else None)
        request = urllib.request.Request("http://127.0.0.1:%d%s" % (self.port, path), data=data, method=method)
        if token is not None:
            request.add_header("Authorization", "Bearer " + (self.token if token == "" else token))
        request.add_header("Content-Type", "application/json")
        try:
            with urllib.request.urlopen(request, timeout=10) as answer:
                return answer.status, answer.read(), dict(answer.headers)
        except urllib.error.HTTPError as error:
            return error.code, error.read(), dict(error.headers)


class Watching:
    """The multipart stream of /v1/video: `next()` is the next picture."""

    def __init__(self, connection, response):
        self.connection = connection
        self.response = response

    def next(self):
        line = self.response.fp.readline()
        while line and line.strip() != b"--frame":
            line = self.response.fp.readline()
        if not line:
            return None
        length = 0
        while True:
            header = self.response.fp.readline().strip()
            if not header:
                break
            if header.lower().startswith(b"content-length:"):
                length = int(header.split(b":")[1])
        data = self.response.fp.read(length)
        return data if len(data) == length else None

    def close(self):
        #  The response holds the socket of a connection that closes at the end of the answer.
        self.response.close()
        self.connection.close()


class AgentTest(unittest.TestCase):
    def setUp(self):
        self.agent = Running()
        self.addCleanup(self.agent.close)

    def json(self, method, path, body=None, **kwargs):
        status, data, _ = self.agent.ask(method, path, body, **kwargs)
        return status, json.loads(data.decode())

    def test_ping_needs_no_token(self):
        status, body = self.json("GET", "/v1/ping", token=None)
        self.assertEqual(status, 200)
        self.assertTrue(body["ok"])

    def test_ping_and_info_say_what_this_agent_can_do(self):
        for path in ("/v1/ping", "/v1/info"):
            status, body = self.json("GET", path)
            self.assertEqual(status, 200)
            self.assertEqual(body["version"], agent.VERSION)
            for feature in ("tap_kind", "app", "bot_file", "touch", "app_list", "heat", "power", "display", "models"):
                self.assertIn(feature, body["features"], "AIPlaysAll asks for %s before it plays itself" % feature)

    def test_the_models_are_given_whole_or_not_at_all(self):
        self.assertEqual(self.json("GET", "/v1/models"), (200, {"folder": "", "files": []}), "no models yet")
        self.assertEqual(self.json("GET", "/v1/models/file?name=predictor.onnx")[0], 404)
        os.makedirs(self.agent.models)
        for name in agent.MODEL_FILES[:-1]:
            with open(os.path.join(self.agent.models, name), "wb") as handle:
                handle.write(name.encode())
        self.assertEqual(self.json("GET", "/v1/models")[1]["files"], [], "one file missing: none is given")
        with open(os.path.join(self.agent.models, agent.MODEL_FILES[-1]), "wb") as handle:
            handle.write(b"anchors")
        status, body = self.json("GET", "/v1/models")
        self.assertEqual(status, 200)
        self.assertEqual([one["name"] for one in body["files"]], list(agent.MODEL_FILES))
        self.assertEqual(body["files"][4], {"name": "predictor.onnx", "size": len(b"predictor.onnx")})
        status, data, _ = self.agent.ask("GET", "/v1/models/file?name=predictor.onnx")
        self.assertEqual((status, data), (200, b"predictor.onnx"))
        for name in ("model_detector_encounter_cut.tflite", "../token", "", "predictor.onnx/.."):
            self.assertEqual(self.json("GET", "/v1/models/file?name=" + name)[0], 400, name)
        self.assertEqual(self.json("GET", "/v1/models", token=None)[0], 401)
        self.assertEqual(self.json("GET", "/v1/models/file?name=predictor.onnx", token=None)[0], 401)

    def test_the_token_is_needed(self):
        self.assertEqual(self.json("GET", "/v1/info", token=None)[0], 401)
        self.assertEqual(self.json("GET", "/v1/info", token="wrong")[0], 401)
        self.assertEqual(self.json("POST", "/v1/tap", {"x": 1, "y": 1}, token="wrong")[0], 401)
        self.assertEqual(self.agent.calls(), [])

    def test_info_takes_the_override_size(self):
        status, body = self.json("GET", "/v1/info")
        self.assertEqual(status, 200)
        self.assertEqual((body["model"], body["android"], body["width"], body["height"]), ("FakePhone", "14", 1000, 2200))

    def test_screen_is_a_png_without_the_noise(self):
        status, data, headers = self.agent.ask("GET", "/v1/screen")
        self.assertEqual(status, 200)
        self.assertTrue(data.startswith(b"\x89PNG"))
        self.assertEqual(struct.unpack(">II", data[16:24]), (48, 96))
        self.assertEqual((headers["X-Screen-Width"], headers["X-Screen-Height"]), ("48", "96"))
        self.assertEqual(self.agent.calls(), ["exec-out screencap -p"])

    @unittest.skipUnless(shutil.which("ffmpeg"), "ffmpeg is not installed")
    def test_screen_as_jpeg_comes_from_the_raw_picture(self):
        status, data, headers = self.agent.ask("GET", "/v1/screen?format=jpeg")
        self.assertEqual(status, 200)
        self.assertTrue(data.startswith(b"\xff\xd8"))
        self.assertEqual(headers["Content-Type"], "image/jpeg")
        self.assertEqual((headers["X-Screen-Width"], headers["X-Screen-Height"]), ("48", "96"))
        self.assertEqual(self.agent.calls(), ["exec-out screencap"])

    def test_raw_screen_is_read_with_both_headers(self):
        pixels = bytes(4 * 2 * 3)
        for header in (struct.pack("<III", 2, 3, 1), struct.pack("<IIII", 2, 3, 5, 0)):
            width, height, form, data = agent.raw_screen(b"noise\n" + header + pixels)
            self.assertEqual((width, height, len(data)), (2, 3, len(pixels)))
        self.assertIsNone(agent.raw_screen(b"\x89PNG not raw"))

    def test_tap_is_a_press(self):
        self.assertEqual(self.json("POST", "/v1/tap", {"x": 300, "y": 400})[0], 200)
        self.assertEqual(self.json("POST", "/v1/tap", {"x": 5, "y": 6, "ms": 80})[0], 200)
        self.assertEqual(self.agent.calls(), ["shell input swipe 300 400 300 400 120", "shell input swipe 5 6 5 6 80"])

    def test_other_kinds_of_tap(self):
        self.assertEqual(self.json("POST", "/v1/tap", {"x": 7, "y": 8, "kind": "tap"})[0], 200)
        self.assertEqual(self.json("POST", "/v1/tap", {"x": 9, "y": 10, "ms": 80, "kind": "motion"})[0], 200)
        self.assertEqual(self.json("POST", "/v1/tap", {"x": 11, "y": 12, "kind": "press"})[0], 200)
        self.assertEqual(self.agent.calls(), ["shell input tap 7 8",
                                              "shell input motionevent DOWN 9 10; sleep 0.08; input motionevent UP 9 10",
                                              "shell input swipe 11 12 11 12 120"])
        before = len(self.agent.calls())
        self.assertEqual(self.json("POST", "/v1/tap", {"x": 1, "y": 2, "kind": "rm -rf"})[0], 400)
        self.assertEqual(self.json("POST", "/v1/tap", {"x": 1, "y": 2, "kind": 5})[0], 400)
        self.assertEqual(len(self.agent.calls()), before)                   # (a wrong kind reaches no phone)

    def test_swipe(self):
        self.assertEqual(self.json("POST", "/v1/swipe", {"x1": 1, "y1": 2, "x2": 3, "y2": 4})[0], 200)
        self.assertEqual(self.agent.calls(), ["shell input swipe 1 2 3 4 300"])

    def test_swipes_are_one_command(self):
        status, _ = self.json("POST", "/v1/swipes", {"strokes": [[1, 2, 3, 4, 100], [5, 6, 7, 8, 200]]})
        self.assertEqual(status, 200)
        self.assertEqual(self.agent.calls(), ["shell input swipe 1 2 3 4 100; input swipe 5 6 7 8 200"])

    def test_touch_events_are_one_command(self):
        status, body = self.json("POST", "/v1/touch", {"events": [["DOWN", 10, 20], ["MOVE", 11, 22], ["UP", 12, 400]]})
        self.assertEqual(status, 200)
        self.assertIn("out", body)
        self.assertEqual(self.agent.calls(),
                         ["shell { input motionevent DOWN 10 20; input motionevent MOVE 11 22; input motionevent UP 12 400; } 2>&1"])

    def test_touch_events_are_checked(self):
        for bad in ([], [["PRESS", 1, 2]], [["DOWN", 1]], [["DOWN", -1, 2]], [["DOWN", 1.5, 2]], [["DOWN", "1; reboot", 2]],
                    [["DOWN", 1, 2]] * (agent.MAX_TOUCHES + 1), "DOWN 1 2", [("DOWN", 1, 2, 3)]):
            self.assertEqual(self.json("POST", "/v1/touch", {"events": bad})[0], 400, bad)
        self.assertEqual(self.agent.calls(), [])

    def test_keys(self):
        self.assertEqual(self.json("POST", "/v1/key", {"key": "back"})[0], 200)
        self.assertEqual(self.json("POST", "/v1/key", {"keycode": 66})[0], 200)
        self.assertEqual(self.json("POST", "/v1/wake", {})[0], 200)
        self.assertEqual(self.agent.calls(), ["shell input keyevent 4", "shell input keyevent 66", "shell input keyevent 224"])

    def test_text_has_no_way_out_to_a_shell(self):
        self.assertEqual(self.json("POST", "/v1/text", {"text": "a b.c"})[0], 200)
        self.assertEqual(self.json("POST", "/v1/text", {"text": "Lapras&cp1745"})[0], 200)
        self.assertEqual(self.agent.calls(), ["shell input text 'a%sb.c'", "shell input text 'Lapras&cp1745'"])
        for bad in ("x; reboot", "$(id)", "a`b`", "a|b", "a'&reboot&'b", "a\nb", "ab\n", "é", "'", '"', "a>b"):
            self.assertEqual(self.json("POST", "/v1/text", {"text": bad})[0], 400, bad)
        self.assertEqual(self.json("POST", "/v1/text", {"text": "x" * 201})[0], 400)
        self.assertEqual(len(self.agent.calls()), 2)

    def wait_for_state(self, running, timeout=10.0):
        """The state of the start of the game (/v1/app) once it is (not) running."""
        end = time.time() + timeout
        while True:
            status, body = self.json("POST", "/v1/app", {"action": "state", "package": GAME})
            self.assertEqual(status, 200)
            if body["running"] == running or time.time() > end:
                return body
            time.sleep(0.05)

    def test_the_game_is_closed_and_started(self):
        self.assertEqual(self.json("POST", "/v1/app", {"action": "stop", "package": GAME})[0], 200)
        status, body = self.json("POST", "/v1/app", {"action": "start", "package": GAME})
        self.assertEqual((status, body), (200, {"ok": True}))
        state = self.wait_for_state(False)
        self.assertEqual(state, {"ok": True, "running": False, "code": 0, "error": ""})
        self.assertEqual(self.agent.calls(), ["shell am force-stop " + GAME,
                                              "shell monkey -p " + GAME + " -c android.intent.category.LAUNCHER 1"])
        #  (the other store's app, too)
        self.assertEqual(self.json("POST", "/v1/app", {"action": "stop", "package": GAME + ".ares"})[0], 200)
        self.assertEqual(self.agent.calls()[-1], "shell am force-stop " + GAME + ".ares")

    def test_a_game_that_does_not_start_says_what_monkey_said(self):
        os.environ["FAKE_MONKEY_FAIL"] = "** No activities found to run, monkey aborted."
        self.addCleanup(os.environ.pop, "FAKE_MONKEY_FAIL", None)
        self.assertEqual(self.json("POST", "/v1/app", {"action": "start", "package": GAME})[0], 200)
        state = self.wait_for_state(False)
        self.assertEqual((state["running"], state["code"]), (False, 1))
        self.assertIn("No activities found", state["error"])
        #  (asked again: the same)
        self.assertEqual(self.json("POST", "/v1/app", {"action": "state", "package": GAME})[1]["code"], 1)

    def test_the_start_is_not_waited_for(self):
        os.environ["FAKE_MONKEY_HANG"] = "30"                  # monkey does not come back while the game starts
        self.addCleanup(os.environ.pop, "FAKE_MONKEY_HANG", None)
        began = time.time()
        self.assertEqual(self.json("POST", "/v1/app", {"action": "start", "package": GAME})[0], 200)
        self.assertLess(time.time() - began, 5)
        state = self.json("POST", "/v1/app", {"action": "state", "package": GAME})[1]
        self.assertEqual((state["running"], state["code"], state["error"]), (True, 0, ""))
        #  the command is let go of (it is killed; the game itself goes on) and there is nothing to ask about any more
        self.assertEqual(self.json("POST", "/v1/app", {"action": "end", "package": GAME})[0], 200)
        self.assertEqual(self.json("POST", "/v1/app", {"action": "state", "package": GAME})[0], 409)
        self.assertEqual(self.json("POST", "/v1/app", {"action": "end", "package": GAME})[0], 200)
        #  a new start lets go of the one that still runs
        self.assertEqual(self.json("POST", "/v1/app", {"action": "start", "package": GAME})[0], 200)
        self.assertEqual(self.json("POST", "/v1/app", {"action": "start", "package": GAME})[0], 200)
        self.assertEqual(self.json("POST", "/v1/app", {"action": "end", "package": GAME})[0], 200)

    def test_the_installed_apps_are_listed_the_play_store_one_first(self):
        status, body = self.json("POST", "/v1/app", {"action": "list"})
        self.assertEqual((status, body), (200, {"ok": True, "packages": [GAME, GAME + ".ares"]}))
        self.assertEqual(self.agent.calls(), ["shell pm list packages pokemongo"])
        #  (the same with a package in the body, and an app that /v1/app could not close is not in the list)
        self.assertEqual(self.json("POST", "/v1/app", {"action": "list", "package": "whatever"})[1]["packages"], [GAME, GAME + ".ares"])

    def test_the_list_of_apps_in_other_cases(self):
        for answer, expected in (("package:com.nianticlabs.pokemongo.ares", [GAME + ".ares"]),
                                 ("package:com.nianticlabs.pokemongo.b|package:com.nianticlabs.pokemongo.a|package:com.nianticlabs.pokemongo",
                                  [GAME, GAME + ".a", GAME + ".b"]),
                                 ("package:com.nianticlabs.pokemongo  |junk|package:com.nianticlabs.pokemongo|Error: no", [GAME]),
                                 ("package:com.example.pokemongo.fan", []), ("<empty>", [])):
            os.environ["FAKE_PACKAGES"] = answer
            self.addCleanup(os.environ.pop, "FAKE_PACKAGES", None)
            self.assertEqual(self.json("POST", "/v1/app", {"action": "list"})[1]["packages"], expected, answer)

    def test_the_list_of_apps_says_when_the_phone_does_not_answer(self):
        os.environ["FAKE_ADB_FAIL"] = "1"
        self.addCleanup(os.environ.pop, "FAKE_ADB_FAIL", None)
        status, body = self.json("POST", "/v1/app", {"action": "list"})
        self.assertEqual(status, 502)
        self.assertIn("device offline", body["error"])

    def heat_file(self, text):
        path = os.path.join(self.agent.folder.name, "temp")
        if text is not None:
            with open(path, "w", encoding="utf-8") as handle:
                handle.write(text)
        self.agent.phone.heat_file = path

    def test_the_temperatures_are_those_of_the_battery_and_of_the_processor(self):
        self.heat_file("54321\n")
        status, body = self.json("GET", "/v1/heat")
        self.assertEqual((status, body), (200, {"ok": True, "phone": 31.2, "pi": 54.321}))
        self.assertEqual(self.agent.calls(), ["shell dumpsys battery"])

    def test_the_temperatures_need_the_token(self):
        self.assertEqual(self.json("GET", "/v1/heat", token=None)[0], 401)
        self.assertEqual(self.json("GET", "/v1/heat", token="wrong")[0], 401)
        self.assertEqual(self.agent.calls(), [])

    def test_the_temperatures_of_other_answers(self):
        for answer, expected in (("  temperature: 430", 43.0), ("temperature: -25", -2.5), ("  temperature:0", 0.0),
                                 ("  voltage: 4000|  temperature: 395|  technology: Li-ion", 39.5),
                                 ("  Temperature: 300", None), ("  temperature: warm", None), ("  mytemperature: 300", None),
                                 ("Error: no battery service", None), ("<empty>", None)):
            os.environ["FAKE_BATTERY"] = answer
            self.addCleanup(os.environ.pop, "FAKE_BATTERY", None)
            self.heat_file("1000")
            self.assertEqual(self.json("GET", "/v1/heat")[1], {"ok": True, "phone": expected, "pi": 1.0}, answer)

    def test_the_temperature_of_the_processor_in_other_cases(self):
        for text, expected in (("0", 0.0), ("  72000  \n", 72.0), ("-5000", -5.0), ("1500", 1.5), ("warm", None), ("", None), ("72.5", None)):
            self.heat_file(text)
            self.assertEqual(self.json("GET", "/v1/heat")[1]["pi"], expected, repr(text))
        self.heat_file(None)                            #  (a file that is not there: another machine than a Pi)
        self.agent.phone.heat_file = os.path.join(self.agent.folder.name, "no-such-file")
        self.assertEqual(self.json("GET", "/v1/heat")[1], {"ok": True, "phone": 31.2, "pi": None})

    def test_the_temperatures_say_nothing_of_a_phone_that_does_not_answer(self):
        self.heat_file("50000")
        os.environ["FAKE_ADB_FAIL"] = "1"
        self.addCleanup(os.environ.pop, "FAKE_ADB_FAIL", None)
        self.assertEqual(self.json("GET", "/v1/heat"), (200, {"ok": True, "phone": None, "pi": 50.0}))

    def fake(self, name, text):
        os.environ[name] = text
        self.addCleanup(os.environ.pop, name, None)

    def test_the_power_is_the_screen_that_is_on_and_the_lock_screen_that_is_not_there(self):
        status, body = self.json("GET", "/v1/power")
        self.assertEqual((status, body), (200, {"ok": True, "awake": True, "locked": False}))
        self.assertEqual(self.agent.calls(), ["shell dumpsys power", "shell dumpsys window"])

    def test_the_power_needs_the_token(self):
        self.assertEqual(self.json("GET", "/v1/power", token=None)[0], 401)
        self.assertEqual(self.json("GET", "/v1/power", token="wrong")[0], 401)
        self.assertEqual(self.json("POST", "/v1/unlock", {}, token=None)[0], 401)
        self.assertEqual(self.json("POST", "/v1/unlock", {}, token="wrong")[0], 401)
        self.assertEqual(self.agent.calls(), [])

    def test_the_screen_that_is_on_in_other_answers(self):
        for answer, expected in (("  mWakefulness=Asleep", False), ("  mWakefulness=Dozing", False), ("  mWakefulness=Awake", True),
                                 ("Power Manager State:|  mWakefulnessChanging=false|  mWakefulness=Awake|  mBootCompleted=true", True),
                                 ("  mwakefulness=awake", False), ("  mWakefulness= Awake", False), ("Awake", False),
                                 ("Error: no power service", False), ("<empty>", False)):
            self.fake("FAKE_POWER", answer)
            self.assertEqual(self.json("GET", "/v1/power?only=awake")[1], {"ok": True, "awake": expected}, answer)

    def test_the_lock_screen_in_other_answers(self):
        for answer, expected in (("  mKeyguardShowing=true", True), ("  isKeyguardShowing=true", True), ("  mShowingLockscreen=true", True),
                                 ("  KeyguardShowing=true", True), ("  mKeyguardShowing=false", False), ("  mShowingLockscreen=false", False),
                                 ("  mCurrentFocus=null|  mKeyguardShowing=false|  isKeyguardShowing=true|  mOther=1", True),
                                 ("  mkeyguardshowing=true", False), ("  mKeyguardShowing = true", False), ("  KeyguardShowing=True", False),
                                 ("  mKeyguardGoingAway=true", False), ("Error: no window service", False), ("<empty>", False)):
            self.fake("FAKE_WINDOW", answer)
            self.assertEqual(self.json("GET", "/v1/power?only=locked")[1], {"ok": True, "locked": expected}, answer)

    def test_the_power_can_be_asked_in_part(self):
        self.assertEqual(self.json("GET", "/v1/power?only=awake")[1], {"ok": True, "awake": True})
        self.assertEqual(self.agent.calls(), ["shell dumpsys power"])
        self.assertEqual(self.json("GET", "/v1/power?only=locked")[1], {"ok": True, "locked": False})
        self.assertEqual(self.agent.calls(), ["shell dumpsys power", "shell dumpsys window"])
        self.fake("FAKE_POWER", "  mWakefulness=Asleep")
        self.fake("FAKE_WINDOW", "  mShowingLockscreen=true")
        self.assertEqual(self.json("GET", "/v1/power")[1], {"ok": True, "awake": False, "locked": True})

    def test_the_power_is_only_asked_in_the_ways_there_are(self):
        for path in ("/v1/power?only=", "/v1/power?only=asleep", "/v1/power?only=Awake", "/v1/power?only=awake,locked", "/v1/power?only=battery"):
            self.assertEqual(self.json("GET", path)[0], 400, path)
        self.assertEqual(self.agent.calls(), [])

    def test_the_power_says_nothing_of_a_phone_that_does_not_answer(self):
        self.fake("FAKE_ADB_FAIL", "1")
        for path in ("/v1/power", "/v1/power?only=awake", "/v1/power?only=locked"):
            status, body = self.json("GET", path)
            self.assertEqual(status, 502, path)
            self.assertIn("device offline", body["error"])

    def test_the_lock_screen_is_dismissed_with_the_command_of_android(self):
        self.assertEqual(self.json("POST", "/v1/unlock", {}), (200, {"ok": True}))
        self.assertEqual(self.agent.calls(), ["shell wm dismiss-keyguard"])

    def test_the_lock_screen_is_not_dismissed_on_a_phone_that_does_not_answer(self):
        self.fake("FAKE_ADB_FAIL", "1")
        status, body = self.json("POST", "/v1/unlock", {})
        self.assertEqual(status, 502)
        self.assertIn("device offline", body["error"])

    def display_files(self):
        """The three files of the display in the folder of the test (not in the home folder of whoever runs it)."""
        folder = self.agent.folder.name
        phone = self.agent.phone
        phone.wm_file = os.path.join(folder, "wm.json")
        phone.allow_file = os.path.join(folder, "allow")
        phone.no_adapt_file = os.path.join(folder, "no_adapt")
        return phone

    def test_the_display_is_the_size_of_the_screen_and_the_files_of_the_pi(self):
        phone = self.display_files()
        status, body = self.json("GET", "/v1/display")
        self.assertEqual(status, 200)
        self.assertEqual(body, {"ok": True, "wm": "Physical size: 1080x2340\nOverride size: 1000x2200\n", "record": None, "allow": False,
                                "no_adapt": False, "paths": {"record": phone.wm_file, "allow": phone.allow_file, "no_adapt": phone.no_adapt_file}})
        self.assertEqual(self.agent.calls(), ["shell wm size"])

    def test_the_lines_of_wm_size_end_the_same_way_whatever_adb_did(self):
        self.display_files()
        self.fake("FAKE_WM_FILE", os.path.join(self.agent.folder.name, "no-such-file"))
        self.assertEqual(self.json("GET", "/v1/display?only=wm")[1]["wm"], "Physical size: 1080x2340\nOverride size: 1000x2200\n")
        self.fake("FAKE_CRLF", "1")
        self.assertEqual(self.json("GET", "/v1/display?only=wm")[1]["wm"], "Physical size: 1080x2340\nOverride size: 1000x2200\n")
        self.assertEqual(self.json("GET", "/v1/info")[1]["width"], 1000)         #  (and /v1/info reads the same text)

    def test_the_display_needs_the_token(self):
        self.display_files()
        self.assertEqual(self.json("GET", "/v1/display", token=None)[0], 401)
        self.assertEqual(self.json("GET", "/v1/display", token="wrong")[0], 401)
        self.assertEqual(self.json("POST", "/v1/display", {"action": "reset"}, token=None)[0], 401)
        self.assertEqual(self.json("POST", "/v1/display", {"action": "reset"}, token="wrong")[0], 401)
        self.assertEqual(self.agent.calls(), [])

    def test_the_display_can_be_asked_in_part(self):
        phone = self.display_files()
        with open(phone.allow_file, "w", encoding="utf-8"):
            pass
        status, body = self.json("GET", "/v1/display?only=files")
        self.assertEqual(status, 200)
        self.assertEqual(sorted(body), ["allow", "no_adapt", "ok", "paths", "record"])
        self.assertEqual((body["allow"], body["no_adapt"]), (True, False))
        self.assertEqual(self.agent.calls(), [])                #  (the files are the Pi's: the phone is not asked)
        status, body = self.json("GET", "/v1/display?only=wm")
        self.assertEqual((status, body), (200, {"ok": True, "wm": "Physical size: 1080x2340\nOverride size: 1000x2200\n"}))
        self.assertEqual(self.agent.calls(), ["shell wm size"])

    def test_the_display_is_only_asked_in_the_ways_there_are(self):
        self.display_files()
        for path in ("/v1/display?only=", "/v1/display?only=Wm", "/v1/display?only=wm,files", "/v1/display?only=size", "/v1/display?only=record"):
            self.assertEqual(self.json("GET", path)[0], 400, path)
        self.assertEqual(self.agent.calls(), [])

    def test_the_display_says_nothing_of_a_phone_that_does_not_answer(self):
        self.display_files()
        self.fake("FAKE_ADB_FAIL", "1")
        for path in ("/v1/display", "/v1/display?only=wm"):
            status, body = self.json("GET", path)
            self.assertEqual(status, 502, path)
            self.assertIn("device offline", body["error"])
        self.assertEqual(self.json("GET", "/v1/display?only=files")[0], 200)     #  (the files are there anyway)

    def test_the_display_is_changed_in_the_steps_of_the_bot_of_the_pi(self):
        phone = self.display_files()
        wm = os.path.join(self.agent.folder.name, "fake-wm")
        self.fake("FAKE_WM_FILE", wm)
        record = {"action": "record", "set": "1080x1348", "time": 1234.5, "model": "Pixel 7", "was": "1080x2400"}
        self.assertEqual(self.json("POST", "/v1/display", record), (200, {"ok": True}))
        with open(phone.wm_file, encoding="utf-8") as handle:
            self.assertEqual(json.load(handle), {"set": "1080x1348", "time": 1234.5, "model": "Pixel 7", "was": "1080x2400"})
        with open(phone.wm_file, encoding="utf-8") as handle:
            self.assertEqual(self.json("GET", "/v1/display?only=files")[1]["record"], handle.read())
        self.assertEqual(self.json("POST", "/v1/display", {"action": "size", "size": "1080x1348"}), (200, {"ok": True}))
        self.assertEqual(self.json("GET", "/v1/display?only=wm")[1]["wm"], "Physical size: 1080x2340\nOverride size: 1080x1348\n")
        self.assertEqual(self.json("POST", "/v1/display", {"action": "reset"}), (200, {"ok": True}))
        self.assertEqual(self.json("GET", "/v1/display?only=wm")[1]["wm"], "Physical size: 1080x2340\n")
        self.assertEqual(self.json("POST", "/v1/display", {"action": "forget"}), (200, {"ok": True}))
        self.assertFalse(os.path.exists(phone.wm_file))
        self.assertEqual(self.json("POST", "/v1/display", {"action": "forget"}), (200, {"ok": True}))     #  (nothing to forget is fine)
        self.assertEqual(self.agent.calls(), ["shell wm size 1080x1348", "shell wm size", "shell wm size reset", "shell wm size"])

    def test_the_size_goes_with_a_record_that_names_it(self):
        phone = self.display_files()
        size = {"action": "size", "size": "1080x1348"}
        status, body = self.json("POST", "/v1/display", size)                       #  no record at all
        self.assertEqual(status, 409)
        self.assertIn("write down", body["error"])
        with open(phone.wm_file, "w", encoding="utf-8") as handle:
            handle.write("not json")
        self.assertEqual(self.json("POST", "/v1/display", size)[0], 409)
        for text in ("[]", "null", '"1080x1348"', '{"set": 5}', '{"set": "1080x1349"}', '{}'):
            with open(phone.wm_file, "w", encoding="utf-8") as handle:
                handle.write(text)
            self.assertEqual(self.json("POST", "/v1/display", size)[0], 409, text)
        self.assertEqual(self.agent.calls(), [])
        with open(phone.wm_file, "w", encoding="utf-8") as handle:
            handle.write('{"set": "1080x1348"}')
        self.assertEqual(self.json("POST", "/v1/display", size)[0], 200)
        self.assertEqual(self.agent.calls(), ["shell wm size 1080x1348"])

    def test_the_size_is_not_changed_when_the_pi_is_told_not_to(self):
        phone = self.display_files()
        with open(phone.wm_file, "w", encoding="utf-8") as handle:
            handle.write('{"set": "1080x1348"}')
        with open(phone.no_adapt_file, "w", encoding="utf-8"):
            pass
        status, body = self.json("POST", "/v1/display", {"action": "size", "size": "1080x1348"})
        self.assertEqual(status, 409)
        self.assertIn("is not changed", body["error"])
        self.assertIn(phone.no_adapt_file, body["error"])
        self.assertEqual(self.json("POST", "/v1/display", {"action": "reset"})[0], 200)       #  (putting it back is always allowed)
        self.assertEqual(self.agent.calls(), ["shell wm size reset"])

    def test_the_size_is_only_a_size(self):
        phone = self.display_files()
        for size in ("1080x1348; reboot", "1080x1348 ", " 1080x1348", "1080X1348", "1080*1348", "reset", "-1080x1348", "0x1348", "1080x0",
                     "1080x13", "12x1348", "123456x1348", "1080x123456", "1080x1348x2", "$(id)", "1080x1348\n", "", 1080, None, ["1080x1348"], True):
            with open(phone.wm_file, "w", encoding="utf-8") as handle:
                handle.write(json.dumps({"set": size}))
            self.assertEqual(self.json("POST", "/v1/display", {"action": "size", "size": size})[0], 400, repr(size))
        self.assertEqual(self.json("POST", "/v1/display", {"action": "size"})[0], 400)
        self.assertEqual(self.agent.calls(), [])
        for size in ("100x100", "99999x99999", "1080x1348"):
            with open(phone.wm_file, "w", encoding="utf-8") as handle:
                handle.write(json.dumps({"set": size}))
            self.assertEqual(self.json("POST", "/v1/display", {"action": "size", "size": size})[0], 200, size)
        self.assertEqual(self.agent.calls(), ["shell wm size 100x100", "shell wm size 99999x99999", "shell wm size 1080x1348"])

    def test_the_record_is_only_what_the_bot_of_the_pi_writes(self):
        phone = self.display_files()
        good = {"action": "record", "set": "1080x1348", "time": 1.0, "model": "Pixel 7", "was": "1080x2400"}
        for change in ({"set": "1080x1348; reboot"}, {"set": "1080x13"}, {"set": 5}, {"set": None}, {"was": "1080x2400; id"}, {"was": "1080x2400\n"}, {"set": "1080x1348\n"}, {"was": "abc"}, {"was": "123456x1"},
                       {"was": 5}, {"model": 5}, {"model": "x" * 101}, {"model": None}, {"time": "now"}, {"time": None}, {"time": True}, {"time": [1]}):
            self.assertEqual(self.json("POST", "/v1/display", dict(good, **change))[0], 400, repr(change))
        for key in ("set", "was", "model", "time"):
            body = dict(good)
            del body[key]
            self.assertEqual(self.json("POST", "/v1/display", body)[0], 400, key)
        self.assertFalse(os.path.exists(phone.wm_file))
        for change in ({"was": "0x0"}, {"was": "1080x2400"}, {"model": ""}, {"model": "x" * 100}, {"time": 0}, {"time": -2.5}, {"time": 1700000000}):
            self.assertEqual(self.json("POST", "/v1/display", dict(good, **change))[0], 200, repr(change))
        self.assertEqual(self.agent.calls(), [])

    def test_the_display_is_only_changed_in_the_ways_there_are(self):
        self.display_files()
        for body in ({}, {"action": ""}, {"action": "Reset"}, {"action": "wm"}, {"action": "size reset"}, {"action": None}, {"action": 5}, {"action": ["reset"]}):
            self.assertEqual(self.json("POST", "/v1/display", body)[0], 400, repr(body))
        self.assertEqual(self.agent.calls(), [])

    def test_the_display_is_not_put_back_on_a_phone_that_does_not_answer(self):
        phone = self.display_files()
        with open(phone.wm_file, "w", encoding="utf-8") as handle:
            handle.write('{"set": "1080x1348"}')
        self.fake("FAKE_ADB_FAIL", "1")
        for body in ({"action": "reset"}, {"action": "size", "size": "1080x1348"}):
            status, answer = self.json("POST", "/v1/display", body)
            self.assertEqual(status, 502, repr(body))
            self.assertIn("device offline", answer["error"])
        self.assertEqual(self.json("POST", "/v1/display", {"action": "forget"})[0], 200)       #  (the record is the Pi's own)

    def test_the_record_that_is_too_long_is_cut_off(self):
        phone = self.display_files()
        with open(phone.wm_file, "w", encoding="utf-8") as handle:
            handle.write("x" * (agent.DISPLAY_RECORD_BYTES + 100))
        self.assertEqual(len(self.json("GET", "/v1/display?only=files")[1]["record"]), agent.DISPLAY_RECORD_BYTES)

    def test_nothing_was_started(self):
        self.assertEqual(self.json("POST", "/v1/app", {"action": "state", "package": GAME})[0], 409)

    def test_only_pokemon_go_can_be_closed_and_started(self):
        for body in ({"action": "stop", "package": "com.android.settings"}, {"action": "stop", "package": "com.nianticlabs.pokemongo; reboot"},
                     {"action": "stop", "package": "com.nianticlabs.pokemongo$(id)"}, {"action": "stop", "package": "com.nianticlabs.pokemon"},
                     {"action": "stop", "package": ""}, {"action": "stop", "package": 5}, {"action": "stop"},
                     {"action": "start", "package": "-p"}, {"action": "start", "package": "x" * 100},
                     {"action": "reboot", "package": GAME}, {"package": GAME}, {"action": 1, "package": GAME}):
            self.assertEqual(self.json("POST", "/v1/app", body)[0], 400, body)
        self.assertEqual(self.agent.calls(), [])
        self.assertEqual(self.json("POST", "/v1/app", {"action": "stop", "package": GAME}, token="wrong")[0], 401)
        self.assertEqual(self.json("GET", "/v1/app")[0], 404)

    def test_arguments_are_checked(self):
        cases = [
            ("/v1/tap", {"x": "1; reboot", "y": 1}), ("/v1/tap", {"x": 1}), ("/v1/tap", {"x": -1, "y": 1}),
            ("/v1/tap", {"x": 1.5, "y": 1}), ("/v1/tap", {"x": True, "y": 1}), ("/v1/tap", {"x": 1, "y": 1, "ms": 0}),
            ("/v1/tap", {"x": 1, "y": 1, "ms": 99999}), ("/v1/swipe", {"x1": 1, "y1": 1, "x2": 1}),
            ("/v1/swipes", {"strokes": []}), ("/v1/swipes", {"strokes": [[1, 2, 3]]}),
            ("/v1/swipes", {"strokes": [[1, 2, 3, 4, "5"]]}), ("/v1/swipes", {"strokes": [[0, 0, 0, 0, 1]] * 51}),
            ("/v1/key", {"key": "REBOOT"}), ("/v1/key", {"keycode": 301}), ("/v1/key", {}),
        ]
        for path, body in cases:
            self.assertEqual(self.json("POST", path, body)[0], 400, (path, body))
        self.assertEqual(self.agent.calls(), [])

    def test_the_body_is_checked(self):
        self.assertEqual(self.json("POST", "/v1/tap", raw=b"not json")[0], 400)
        self.assertEqual(self.json("POST", "/v1/tap", raw=b"[1, 2]")[0], 400)
        self.assertEqual(self.json("POST", "/v1/tap", raw=b"x" * (agent.MAX_BODY + 1))[0], 413)

    def test_the_status_page_is_served_without_a_token(self):
        for path in ("/", "/status", "/status?x=1"):
            status, data, headers = self.agent.ask("GET", path, token=None)
            self.assertEqual(status, 200, path)
            self.assertEqual(headers["Content-Type"], "text/html; charset=utf-8")
            self.assertTrue(data.startswith(b"<!DOCTYPE html>"))
            self.assertNotIn(self.agent.token.encode(), data, "the page holds nothing secret")
        #  What it reads is as closed as before: the page is open, the phone and the bot are not.
        for path in ("/v1/info", "/v1/screen", "/v1/bot", "/v1/bot/tests"):
            self.assertEqual(self.agent.ask("GET", path, token=None)[0], 401, path)
        self.assertEqual(self.agent.calls(), [])
        self.assertEqual(self.json("POST", "/", {})[0], 404)

    def test_the_status_page_runs_nothing_but_itself(self):
        status, data, headers = self.agent.ask("GET", "/", token=None)
        html = data.decode("utf-8")
        policy = headers["Content-Security-Policy"]
        #  The policy names the hash of the one script and the one style the page has: nothing else may run.
        for tag, directive in (("script", "script-src"), ("style", "style-src")):
            parts = re.findall(r"<%s>(.*?)</%s>" % (tag, tag), html, re.S)
            self.assertEqual(len(parts), 1, tag)
            digest = base64.b64encode(hashlib.sha256(parts[0].encode("utf-8")).digest()).decode("ascii")
            self.assertIn("%s 'sha256-%s'" % (directive, digest), policy)
        self.assertIn("default-src 'none'", policy)
        self.assertIn("connect-src 'self'", policy)
        self.assertIn("frame-ancestors 'none'", policy)
        self.assertNotIn("unsafe", policy)
        self.assertEqual(headers["X-Content-Type-Options"], "nosniff")
        self.assertEqual(headers["Referrer-Policy"], "no-referrer")
        self.assertEqual(headers["X-Frame-Options"], "DENY")
        #  No address of anywhere else, no markup made from what the agent says, no handler in an attribute.
        self.assertNotRegex(html, r"https?://|//[a-z]")
        self.assertNotRegex(html, r"\son[a-z]+\s*=")
        self.assertNotRegex(html, r"style\s*=\s*[\"']")
        for forbidden in ("innerHTML", "outerHTML", "insertAdjacentHTML", "document.write", "eval(", "new Function", "localStorage"):
            self.assertNotIn(forbidden, html, forbidden)
        #  It asks for the token with the one header the agent wants, and sends it nowhere else.
        self.assertIn('"Authorization": "Bearer " + token', html)
        self.assertEqual(html.count("fetch("), 1)

    def test_the_status_page_script_is_valid_javascript(self):
        node = shutil.which("node")
        if not node:
            self.skipTest("node is not installed")
        script = re.search(r"<script>(.*?)</script>", agent.STATUS_HTML, re.S).group(1)
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, "page.js")
            with open(path, "w", encoding="utf-8") as handle:
                handle.write(script)
            done = subprocess.run([node, "--check", path], capture_output=True, timeout=60)
        self.assertEqual(done.returncode, 0, done.stderr.decode(errors="ignore"))

    def test_every_answer_says_what_it_is(self):
        for path in ("/v1/ping", "/v1/bot/tests", "/nothing"):
            self.assertEqual(self.agent.ask("GET", path)[2]["X-Content-Type-Options"], "nosniff", path)

    def test_other_things_are_not_there(self):
        self.assertEqual(self.json("GET", "/v1/shell")[0], 404)
        self.assertEqual(self.json("POST", "/v1/info", {})[0], 404)
        self.assertEqual(self.json("DELETE", "/v1/tap")[0], 405)


class VideoTest(unittest.TestCase):
    def setUp(self):
        self.agent = Running()
        self.addCleanup(self.agent.close)

    def test_the_live_picture_is_a_stream_of_jpegs(self):
        watching = self.agent.watch()
        self.addCleanup(watching.close)
        self.assertEqual(watching.response.status, 200)
        self.assertIn("multipart/x-mixed-replace", watching.response.getheader("Content-Type"))
        pictures = [watching.next() for _ in range(4)]
        for picture in pictures:
            self.assertTrue(picture.startswith(b"\xff\xd8") and picture.endswith(b"\xff\xd9"))
        self.assertEqual(len(set(pictures)), 4, "each picture is a new one")
        self.assertEqual(self.agent.video_starts(), 1)

    def test_ffmpeg_does_not_wait_for_more_video(self):
        #  A still phone screen sends little video: a big probe or an fps filter gave no picture.
        pipeline = agent.VideoPipeline(agent.Adb())
        record, decode = pipeline._commands(10, 480)
        self.assertIn("screenrecord", record)
        self.assertNotIn("fps=", " ".join(decode))
        self.assertEqual(decode[decode.index("-probesize") + 1], "32")
        self.assertEqual(decode[decode.index("-analyzeduration") + 1], "0")
        self.assertEqual(decode[decode.index("-vf") + 1], "scale=480:-2,format=yuvj420p")
        self.assertNotIn("nobuffer", decode)

    @unittest.skipUnless(shutil.which("ffmpeg"), "ffmpeg is not installed")
    def test_ffmpeg_makes_pictures_while_the_video_goes_on(self):
        #  The real decode command, fed a little H.264 and then nothing (a still screen): the
        #  pictures must come out before the stream ends.
        made = subprocess.run(["ffmpeg", "-loglevel", "error", "-f", "lavfi", "-i", "testsrc=size=320x640:rate=10",
                               "-t", "1", "-c:v", "libx264", "-pix_fmt", "yuv420p", "-color_range", "tv", "-f", "h264", "-"],
                              stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
        if made.returncode != 0 or not made.stdout:
            self.skipTest("this ffmpeg cannot make H.264")
        decode = agent.VideoPipeline(agent.Adb())._commands(10, 160)[1]
        process = subprocess.Popen(decode, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        self.addCleanup(process.kill)
        process.stdin.write(made.stdout)
        process.stdin.flush()
        first = process.stdout.read1(65536)                #  the pipe stays open
        self.assertTrue(first.startswith(b"\xff\xd8"), process.stderr.read1(4096) if not first else first[:8])

    def test_the_fps_limit_keeps_the_last_picture(self):
        pipeline = agent.VideoPipeline(agent.Adb())
        pipeline.running = True         #  so wait() waits for a new picture
        now = time.monotonic()
        self.assertTrue(pipeline._offer(b"one", 10, now))
        self.assertFalse(pipeline._offer(b"two", 10, now + 0.01))     #  too soon: it waits
        self.assertFalse(pipeline._offer(b"three", 10, now + 0.02))   #  and a newer one takes its place
        self.assertEqual(pipeline.frame, b"one")
        picture, serial, _ = pipeline.wait(1, 2)
        self.assertEqual((picture, serial), (b"three", 2), "the last one still goes out")
        picture, serial, _ = pipeline.wait(2, 0.3)
        self.assertEqual(serial, 2, "two was never sent")

    def test_the_token_and_the_arguments_are_checked(self):
        for token in (None, "wrong"):
            watching = self.agent.watch(token=token)
            self.assertEqual(watching.response.status, 401)
            watching.close()
        for query in ("?fps=0", "?fps=31", "?fps=x", "?width=50", "?width=99999", "?fps=10;reboot"):
            watching = self.agent.watch(query)
            self.assertEqual(watching.response.status, 400, query)
            watching.close()
        self.assertEqual(self.agent.video_starts(), 0, "nothing was started for them")

    def test_one_pipeline_serves_all_who_look(self):
        first = self.agent.watch()
        second = self.agent.watch("?fps=5&width=300")
        self.addCleanup(first.close)
        self.addCleanup(second.close)
        self.assertIsNotNone(first.next())
        self.assertIsNotNone(second.next())
        self.assertIsNotNone(first.next())
        self.assertEqual(self.agent.video_starts(), 1)

    def test_a_viewer_that_wants_more_starts_the_pipeline_again_with_it(self):
        #  The small picture of the setup (10 a second, 540 wide), then the stream in OBS (15, 720).
        video = self.agent.phone.video
        first = self.agent.watch("?fps=10&width=540")
        self.addCleanup(first.close)
        self.assertIsNotNone(first.next())
        self.assertEqual(video.params, (10, 540))
        second = self.agent.watch("?fps=15&width=720")
        self.addCleanup(second.close)
        self.assertIsNotNone(second.next())
        self.assertEqual(video.params, (15, 720))
        deadline = time.monotonic() + 5
        while self.agent.video_starts() < 2 and time.monotonic() < deadline:
            time.sleep(0.05)
        self.assertEqual(self.agent.video_starts(), 2, "started again with the most that is asked")
        self.assertIsNotNone(first.next(), "the first viewer goes on")
        #  Less is not a reason to start again.
        third = self.agent.watch("?fps=5&width=300")
        self.addCleanup(third.close)
        self.assertIsNotNone(third.next())
        self.assertEqual(video.params, (15, 720))

    def test_the_pipeline_is_started_again_when_it_ends(self):
        #  screenrecord ends by itself after three minutes: the viewer does not notice.
        os.environ["FAKE_VIDEO_FRAMES"] = "2"
        watching = self.agent.watch()
        self.addCleanup(watching.close)
        pictures = [watching.next() for _ in range(7)]
        self.assertTrue(all(p is not None for p in pictures))
        self.assertGreaterEqual(self.agent.video_starts(), 3)

    def test_a_still_screen_gives_the_last_picture_again(self):
        os.environ["FAKE_VIDEO_FRAMES"] = "1"
        os.environ["FAKE_VIDEO_DELAY"] = "30"       #  after its one picture it says nothing for a long time
        watching = self.agent.watch()
        self.addCleanup(watching.close)
        started = time.time()
        first = watching.next()
        second = watching.next()
        self.assertEqual(first, second)
        self.assertLess(time.time() - started, 5)

    def test_it_stops_when_the_last_viewer_has_gone(self):
        watching = self.agent.watch()
        self.assertIsNotNone(watching.next())
        self.assertTrue(self.agent.phone.video.running)
        watching.close()
        for _ in range(60):
            if not self.agent.phone.video.running:
                break
            time.sleep(0.1)
        self.assertFalse(self.agent.phone.video.running)
        #  and a new viewer starts it again
        again = self.agent.watch()
        self.addCleanup(again.close)
        self.assertIsNotNone(again.next())
        self.assertEqual(self.agent.video_starts(), 2)

    def test_what_went_wrong_is_told(self):
        os.environ["FAKE_VIDEO_FAIL"] = "boom: no encoder"
        watching = self.agent.watch()
        self.addCleanup(watching.close)
        self.assertEqual(watching.response.status, 502)
        self.assertIn("boom: no encoder", json.loads(watching.response.read().decode())["error"])

    @unittest.skipUnless(shutil.which("ffmpeg"), "ffmpeg is not installed here")
    def test_the_whole_pipeline_with_ffmpeg(self):
        #  screenrecord (as the fake adb makes it) -> ffmpeg -> JPEG, scaled to the width asked for.
        running = Running()
        running.phone.video.command = None
        self.addCleanup(running.close)
        watching = running.watch("?fps=8&width=135")
        self.addCleanup(watching.close)
        pictures = [watching.next() for _ in range(5)]
        self.assertTrue(all(p is not None and p.startswith(b"\xff\xd8") and p.endswith(b"\xff\xd9") for p in pictures))
        #  A JPEG says its size in the SOF0 marker: 135 wide, 240 high.
        data = pictures[0]
        position = data.find(b"\xff\xc0")
        height, width = struct.unpack(">HH", data[position + 5:position + 9])
        self.assertEqual((width, height), (135, 240))
        self.assertTrue(any("screenrecord" in line and "--output-format=h264" in line for line in running.calls()))

    @unittest.skipUnless(shutil.which("ffmpeg"), "ffmpeg is not installed here")
    def test_scrcpy_that_gives_no_picture_falls_back_to_screenrecord(self):
        #  scrcpy's server is the first choice; one that does not start (here: its file is not there) is
        #  tried VIDEO_SCRCPY_TRIES times, then screenrecord gives the picture.
        running = Running()
        running.phone.video.command = None
        running.phone.video.scrcpy = ("/no/such/scrcpy-server", "3.3.3")
        self.addCleanup(running.close)
        self.assertEqual(running.phone.video.source, "scrcpy")
        watching = running.watch("?fps=8&width=135")
        self.addCleanup(watching.close)
        self.assertEqual(watching.response.status, 200)
        self.assertTrue(watching.next().startswith(b"\xff\xd8"))
        self.assertEqual(running.phone.video.source, "screenrecord")
        self.assertIn("scrcpy's server is not at", running.phone.video.scrcpy_off, "the relay's own words are kept")
        self.assertTrue(any("screenrecord" in line for line in running.calls()))
        #  The next start of the pipeline tries scrcpy's server again.
        running.phone.video._idle_now()
        for _ in range(60):
            if not running.phone.video.running:
                break
            time.sleep(0.1)
        running.phone.video.stopping = False
        running.phone.video.viewers = 0
        running.phone.video.open(8, 135)
        self.addCleanup(running.phone.video.close)
        self.assertEqual(running.phone.video.source, "scrcpy")

    def test_ffmpeg_that_is_not_there_is_told(self):
        adb = agent.Adb([sys.executable, FAKE])
        video = agent.VideoPipeline(adb, None, None, ffmpeg="no-such-ffmpeg-here", retry_delay=0.05)
        video.open(10, 540)
        picture, _, alive = video.first(10)
        self.assertIsNone(picture)
        self.assertFalse(alive)
        self.assertIn("ffmpeg is not installed", video.error)


class ScrcpyTest(unittest.TestCase):
    """scrcpy's server as the live picture: the command line on the phone, and the relay that waits for the
    server and passes its video on (with a made-up adb and a made-up server on a local port)."""

    def test_the_server_gets_a_raw_stream_with_the_dummy_byte(self):
        args = agent.scrcpy_server_args("3.3.1", 0x1234abcd, 1760, 10, display="2")
        self.assertEqual(args[:5], ["CLASSPATH=" + agent.SCRCPY_DEVICE_PATH, "app_process", "/",
                                    "com.genymobile.scrcpy.Server", "3.3.1"])
        self.assertIn("scid=1234abcd", args)
        self.assertIn("display_id=2", args)
        for wanted in ("tunnel_forward=true", "audio=false", "control=false", "video_codec=h264",
                       "max_size=1760", "max_fps=10"):
            self.assertIn(wanted, args)
        #  raw_stream turns the dummy byte off: it must come after it, to turn it on again.
        self.assertGreater(args.index("send_dummy_byte=true"), args.index("raw_stream=true"))
        self.assertEqual(agent.scrcpy_socket_name(0x1234abcd), "scrcpy_1234abcd")

    def test_the_pipeline_starts_the_relay_in_place_of_screenrecord(self):
        pipeline = agent.VideoPipeline(agent.Adb(["adb", "-H", "pi"], serial="R5"), "3", scrcpy=("/tmp/server", "3.3.1"))
        relay, decode = pipeline._commands(10, 704)
        self.assertNotIn("screenrecord", relay)
        self.assertIn("--scrcpy-relay", relay)
        self.assertEqual(relay[relay.index("--scrcpy-version") + 1], "3.3.1")
        self.assertEqual(relay[relay.index("--relay-size") + 1], "1760")
        self.assertIn("--adb-arg=-H", relay)
        self.assertEqual(relay[relay.index("--serial") + 1], "R5")
        self.assertEqual(relay[relay.index("--display") + 1], "3")
        self.assertEqual(decode[decode.index("-f") + 1], "h264", "ffmpeg reads the same H.264 as from screenrecord")
        #  The arguments of the relay are the agent's own.
        self.assertEqual(relay[1], os.path.abspath(agent.__file__))

    def _server(self, answers):
        """A made-up forward: each connection gets the next answer and is closed (None: closed at once)."""
        listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        listener.bind(("127.0.0.1", 0))
        listener.listen(4)
        self.addCleanup(listener.close)

        def serve():
            for answer in answers:
                try:
                    connection, _ = listener.accept()
                except OSError:
                    return
                if answer:
                    connection.sendall(answer)
                connection.close()
        threading.Thread(target=serve, daemon=True).start()
        return listener.getsockname()[1]

    def test_the_relay_waits_for_the_server_and_passes_its_video_on(self):
        #  First adb closes the connection (nothing listens on the phone yet), then the server is there.
        port = self._server([None, b"\x00" + b"H264" * 1000])
        folder = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, folder)
        server_file = os.path.join(folder, "scrcpy-server")
        with open(server_file, "wb") as f:
            f.write(b"jar")
        calls = os.path.join(folder, "calls")
        fake = ("import sys, time\n"
                "open(%r, 'a').write(' '.join(sys.argv[1:]) + '\\n')\n"
                "time.sleep(3) if 'shell' in sys.argv else None\n") % calls
        adb = agent.Adb([sys.executable, "-c", fake])
        out = io.BytesIO()
        self.assertEqual(agent.scrcpy_relay(adb, server_file, "3.3.1", 1760, 10, out=out, port=port, connect_seconds=5), 0)
        self.assertEqual(out.getvalue(), b"H264" * 1000, "the dummy byte is not part of the video")
        with open(calls) as f:
            lines = f.read().splitlines()
        self.assertTrue(lines[0].startswith("push " + server_file + " " + agent.SCRCPY_DEVICE_PATH))
        self.assertRegex(lines[1], r"^forward tcp:%d localabstract:scrcpy_[0-9a-f]{8}$" % port)
        self.assertIn("com.genymobile.scrcpy.Server 3.3.1", lines[2])
        self.assertEqual(lines[-1], "forward --remove tcp:%d" % port, "the forward is taken away again")

    def test_the_relay_says_what_is_missing(self):
        out = io.BytesIO()
        self.assertEqual(agent.scrcpy_relay(agent.Adb(), "/no/such/server", "3.3.1", 1760, 10, out=out), 1)
        self.assertEqual(agent.scrcpy_relay(agent.Adb(), "/no/such/server", "latest", 1760, 10, out=out), 1)
        self.assertEqual(out.getvalue(), b"")

    def test_the_server_that_ended_is_not_waited_for(self):
        listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        listener.bind(("127.0.0.1", 0))
        self.addCleanup(listener.close)
        started = time.monotonic()
        self.assertIsNone(agent.scrcpy_connect(listener.getsockname()[1], started + 5, alive=lambda: False))
        self.assertLess(time.monotonic() - started, 1)

    def test_the_agent_wants_the_exact_version(self):
        with self.assertRaises(SystemExit):
            with contextlib.redirect_stderr(io.StringIO()):
                agent.main(["--video-source", "scrcpy", "--token-file", os.devnull])


class AudioTest(unittest.TestCase):
    """The sound of the phone (/v1/audio): scrcpy's server with sound only, through this agent as its relay (here a
    made-up relay that writes bytes)."""

    def setUp(self):
        self.agent = Running()
        self.addCleanup(self.agent.close)

    def relay(self, script):
        self.agent.phone.audio = agent.AudioRelay(self.agent.phone.adb, command=[sys.executable, "-c", script])

    def listen(self):
        connection = http.client.HTTPConnection("127.0.0.1", self.agent.port, timeout=15)
        connection.request("GET", "/v1/audio", headers={"Authorization": "Bearer " + self.agent.token})
        response = connection.getresponse()
        self.addCleanup(connection.close)
        self.addCleanup(response.close)
        return response

    def test_the_server_gets_the_sound_only_as_raw_pcm(self):
        args = agent.scrcpy_server_args("3.3.3", 0x1234abcd, 1760, 10, audio=True)
        for wanted in ("video=false", "audio=true", "audio_codec=raw", "control=false", "tunnel_forward=true"):
            self.assertIn(wanted, args)
        self.assertNotIn("video_codec=h264", args)
        self.assertGreater(args.index("send_dummy_byte=true"), args.index("raw_stream=true"))

    def test_the_relay_is_this_agent_with_the_sound(self):
        relay = agent.AudioRelay(agent.Adb(["adb", "-H", "pi"], serial="R5"), ("/tmp/server", "3.3.3")).command_line()
        self.assertIn("--scrcpy-relay", relay)
        self.assertIn("--relay-audio", relay)
        self.assertEqual(relay[relay.index("--scrcpy-version") + 1], "3.3.3")
        self.assertEqual(relay[relay.index("--serial") + 1], "R5")

    def test_the_sound_is_passed_on_as_it_comes(self):
        self.relay("import sys, time\nfor i in range(5):\n    sys.stdout.buffer.write(bytes([i]) * 4000); sys.stdout.flush(); time.sleep(0.05)\n")
        response = self.listen()
        self.assertEqual(response.status, 200)
        self.assertEqual(response.getheader("X-Audio-Format"), agent.AUDIO_FORMAT)
        data = response.read()
        self.assertEqual(data, b"".join(bytes([i]) * 4000 for i in range(5)))

    def test_without_the_server_there_is_no_sound(self):
        self.agent.phone.audio = agent.AudioRelay(self.agent.phone.adb)
        status, body, _ = self.agent.ask("GET", "/v1/audio")
        self.assertEqual(status, 501)
        self.assertIn("install-agent.sh", json.loads(body)["error"])
        self.assertFalse(json.loads(self.agent.ask("GET", "/v1/info")[1])["audio"])

    def test_what_went_wrong_is_told(self):
        self.relay("import sys\nsys.stderr.write('the sound of a phone needs Android 11 or newer')\nsys.exit(1)\n")
        status, body, _ = self.agent.ask("GET", "/v1/audio")
        self.assertEqual(status, 502)
        self.assertIn("Android 11", json.loads(body)["error"])

    def test_the_sound_needs_the_token(self):
        self.relay("import sys\nsys.stdout.buffer.write(b'x')\n")
        self.assertEqual(self.agent.ask("GET", "/v1/audio", token=None)[0], 401)

    def test_a_new_listener_ends_the_one_before(self):
        self.relay("import sys, time\nwhile True:\n    sys.stdout.buffer.write(b'ab' * 100); sys.stdout.flush(); time.sleep(0.05)\n")
        first = self.listen()
        self.assertEqual(first.status, 200)
        self.assertTrue(first.read(200))
        second = self.listen()
        self.assertEqual(second.status, 200)
        self.assertTrue(second.read(200))
        #  The first one ends: what is left of it is read to its end.
        first.read()
        self.assertTrue(json.loads(self.agent.ask("GET", "/v1/info")[1])["audio"])


class UpdateTest(unittest.TestCase):
    """POST /v1/update: the agent updates itself from its clone, in a unit of its own (here a made-up command)."""

    def setUp(self):
        self.folder = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.folder)
        self.clone = os.path.join(self.folder, "AIPlaysAll")
        os.makedirs(os.path.join(self.clone, ".git"))
        self.calls = os.path.join(self.folder, "calls")
        fake = "import sys\nopen(%r, 'a').write(' '.join(sys.argv[1:]) + '\\n')\n" % self.calls
        self.updater = agent.Updater(self.folder, command=[sys.executable, "-c", fake], systemctl=[sys.executable, "-c", "print('inactive')"])

    def test_it_is_started_with_the_folder_of_the_clone(self):
        with open(os.path.join(self.folder, "source"), "w") as f:
            f.write(self.clone + "\n")
        self.assertEqual(self.updater.start(), {"started": True, "running": True})
        with open(self.calls) as f:
            self.assertEqual(f.read().strip(), self.clone)

    def test_a_commit_goes_along_and_is_checked(self):
        with open(os.path.join(self.folder, "source"), "w") as f:
            f.write(self.clone + "\n")
        commit = "0123456789abcdef0123456789abcdef01234567"
        self.assertEqual(self.updater.start(commit), {"started": True, "running": True})
        with open(self.calls) as f:
            self.assertEqual(f.read().strip(), self.clone + " " + commit)
        for bad in ("main", "0123", commit.upper(), commit + "; reboot", 12):
            with self.assertRaises(agent.AgentError) as caught:
                self.updater.start(bad)
            self.assertEqual(caught.exception.status, 400)

    def test_without_a_clone_it_says_why(self):
        with self.assertRaises(agent.AgentError) as caught:
            self.updater.start()
        self.assertEqual(caught.exception.status, 409)
        with open(os.path.join(self.folder, "source"), "w") as f:
            f.write("/no/such/folder\n")
        with self.assertRaises(agent.AgentError):
            self.updater.start()

    def test_a_command_that_fails_is_told(self):
        with open(os.path.join(self.folder, "source"), "w") as f:
            f.write(self.clone)
        updater = agent.Updater(self.folder, command=[sys.executable, "-c", "import sys; sys.stderr.write('sudo: a password is required'); sys.exit(1)"],
                                systemctl=[sys.executable, "-c", "print('inactive')"])
        with self.assertRaises(agent.AgentError) as caught:
            updater.start()
        self.assertIn("password", caught.exception.message)

    def test_one_that_runs_is_not_started_twice(self):
        with open(os.path.join(self.folder, "source"), "w") as f:
            f.write(self.clone)
        updater = agent.Updater(self.folder, command=[sys.executable, "-c", "pass"], systemctl=[sys.executable, "-c", "print('active')"])
        self.assertEqual(updater.start(), {"started": False, "running": True})

    def test_the_endpoint_needs_the_token(self):
        running = Running()
        self.addCleanup(running.close)
        self.assertEqual(running.ask("POST", "/v1/update", {}, token=None)[0], 401)
        self.assertIn("update", json.loads(running.ask("GET", "/v1/ping")[1])["features"])

    def test_the_installer_writes_where_the_clone_is(self):
        with open(os.path.join(os.path.dirname(HERE), "install-agent.sh"), encoding="utf-8") as handle:
            self.assertIn('tee "$TARGET/source"', handle.read())

    def by_root(self, sudo_code=0):
        services = os.path.join(self.folder, "services")
        os.makedirs(services, exist_ok=True)
        open(os.path.join(services, agent.UPDATE_SERVICE), "w").close()
        fake = ("import sys\nopen(%r, 'a').write(' '.join(sys.argv[1:]) + '\\n')\n"
                "sys.stderr.write('sudo: a password is required' if %d else '')\nsys.exit(%d)\n") % (self.calls, sudo_code, sudo_code)
        return agent.Updater(self.folder, systemctl=[sys.executable, "-c", "print('inactive')"], service_folder=services,
                             start=[sys.executable, "-c", fake], root_log=os.path.join(self.folder, "root.log"))

    def test_by_root_only_the_service_is_started_and_the_commit_is_written(self):
        updater = self.by_root()
        commit = "0123456789abcdef0123456789abcdef01234567"
        self.assertEqual(updater.start(commit), {"started": True, "running": True})
        with open(self.calls) as f:
            self.assertEqual(f.read().strip(), "start --no-block " + agent.UPDATE_SERVICE)
        with open(os.path.join(self.folder, "update-commit")) as f:
            self.assertEqual(f.read(), commit)
        updater.start()
        self.assertFalse(os.path.exists(os.path.join(self.folder, "update-commit")), "no commit: the newest main")
        self.assertEqual(updater.log_file(), os.path.join(self.folder, "root.log"))
        with self.assertRaises(agent.AgentError) as caught:
            updater.start("main; reboot")
        self.assertEqual(caught.exception.status, 400)

    def test_by_root_a_missing_sudo_rule_is_told(self):
        with self.assertRaises(agent.AgentError) as caught:
            self.by_root(sudo_code=1).start()
        self.assertIn("install-agent.sh", caught.exception.message)


class BotTest(unittest.TestCase):
    """The Pokemon GO bot: what the agent says of it, and how it starts and stops it (with a systemctl that is not one)."""

    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.addCleanup(self.folder.cleanup)
        self.home = self.folder.name
        os.environ["FAKE_SYSTEMCTL_STATE"] = os.path.join(self.home, "service-state")
        os.environ["FAKE_SYSTEMCTL_LOG"] = os.path.join(self.home, "service-calls")
        os.environ.pop("FAKE_SYSTEMCTL_FAIL", None)
        self.addCleanup(lambda: [os.environ.pop(name, None) for name in ("FAKE_SYSTEMCTL_STATE", "FAKE_SYSTEMCTL_LOG", "FAKE_SYSTEMCTL_FAIL")])
        command = (sys.executable, FAKE_SYSTEMCTL)
        self.bot = agent.Bot(self.home, command, command, (sys.executable,))
        self.agent = Running(bot=self.bot)
        self.addCleanup(self.agent.close)
        self.addCleanup(self.bot.stop_test)

    def json(self, method, path, body=None, **kwargs):
        status, data, _ = self.agent.ask(method, path, body, **kwargs)
        return status, json.loads(data.decode())

    def install(self):
        with open(os.path.join(self.home, "gamebot.py"), "w", encoding="utf-8") as handle:
            handle.write("# the bot\n")

    def install_with_tests(self):
        """The bot with its real chapters.py, and a gamebot.py that does what a test of the real one does: it
        says how it ended in the log (FAKE_TEST_HANG: it waits to be stopped; FAKE_TEST_CRASH: it ends without
        a word)."""
        shutil.copy(os.path.join(os.path.dirname(os.path.abspath(agent.__file__)), "..", "chapters.py"), self.home)
        with open(os.path.join(self.home, "gamebot.py"), "w", encoding="utf-8") as handle:
            handle.write(FAKE_GAMEBOT)

    def control(self):
        with open(os.path.join(self.home, "gamebot_control.json"), encoding="utf-8") as handle:
            return json.load(handle)

    def service_calls(self):
        try:
            with open(os.environ["FAKE_SYSTEMCTL_LOG"], encoding="utf-8") as handle:
                return [line.strip() for line in handle if not line.startswith("is-active")]
        except OSError:
            return []

    def test_a_pi_without_the_bot_says_so(self):
        status, state = self.json("GET", "/v1/bot")
        self.assertEqual(status, 200)
        self.assertFalse(state["installed"])
        self.assertFalse(state["running"])
        self.assertEqual(state["log"], [])
        #  Not installed: nothing is started.
        status, body = self.json("POST", "/v1/bot/start", {"options": {"spin": True}})
        self.assertEqual(status, 409)
        self.assertIn("not installed", body["error"])
        self.assertEqual(self.service_calls(), [])

    def test_the_state_is_what_the_bot_keeps(self):
        self.install()
        with open(os.path.join(self.home, "gamebot_control.json"), "w", encoding="utf-8") as handle:
            json.dump({"spin": False, "daily_time": "06:45", "throw_target": "great", "battle": True}, handle)
        with open(os.path.join(self.home, "spin.log"), "w", encoding="utf-8") as handle:
            handle.write("".join("2026-11-26 10:00:%02d  line %d\n" % (n % 60, n) for n in range(100)))
        status, state = self.json("GET", "/v1/bot?lines=3")
        self.assertEqual(status, 200)
        self.assertTrue(state["installed"])
        self.assertFalse(state["running"])
        self.assertFalse(state["options"]["spin"])
        self.assertTrue(state["options"]["catch"], "a switch that was never touched is on, as the bot reads it")
        self.assertFalse(state["options"]["curveball"], "but the ones that start unticked are off")
        self.assertTrue(state["options"]["battle"], "the battles of GO Battle League are an option")
        self.assertTrue(state["options"]["battle_give_up"], "giving up a lost battle is on until it is switched off")
        self.assertFalse(state["options"]["teams_weekly"], "the weekly round of the teams is off until it is switched on")
        self.assertEqual((state["battle_app"], state["battle_league"], state["battle_count"]), ("", "Great League", 5))
        self.assertEqual(state["battles"], {"won": 0, "lost": 0, "list": []})
        self.assertEqual(state["today"], {"caught": 0, "fled": 0, "stops": 0, "won": 0, "lost": 0, "day": time.strftime("%Y-%m-%d")})
        self.assertFalse(state["test"]["running"])
        self.assertEqual((state["daily_time"], state["throw_target"], state["daily_max_min"]), ("06:45", "great", 480))
        self.assertEqual([line.split("  ")[1] for line in state["log"]], ["line 97", "line 98", "line 99"])
        self.assertEqual(self.json("GET", "/v1/bot?lines=0")[0], 400)
        self.assertEqual(self.json("GET", "/v1/bot?lines=201")[0], 400)
        self.assertEqual(self.json("GET", "/v1/bot?lines=x")[0], 400)

    def test_the_files_of_the_battles_can_be_read_and_nothing_else(self):
        team = b'[{"species": "Noctowl"}]'
        with open(os.path.join(self.home, "battle_team.json"), "wb") as handle:
            handle.write(team)
        with open(os.path.join(self.home, "gamebot_control.json"), "w", encoding="utf-8") as handle:
            handle.write("{}")
        status, data, _ = self.agent.ask("GET", "/v1/bot/file?name=battle_team.json")
        self.assertEqual((status, data), (200, team))
        self.assertEqual(self.json("GET", "/v1/bot/file?name=battle_seen.json")[0], 404, "a file that is not there")
        for name in ("gamebot_control.json", "../.ssh/id_rsa", "", "battle_team.json/.."):
            self.assertEqual(self.json("GET", "/v1/bot/file?name=" + name)[0], 400, name)
        self.assertEqual(self.json("GET", "/v1/bot/file?name=battle_team.json", token=None)[0], 401)

    def write_log(self, *lines):
        with open(os.path.join(self.home, "spin.log"), "w", encoding="utf-8") as handle:
            handle.write("".join(line + "\n" for line in lines))

    def test_the_counters_of_today_are_the_last_ones_the_bot_wrote(self):
        today = time.strftime("%Y-%m-%d")
        self.install()
        self.write_log(
            "2020-01-01 10:00:00  Pokémon CAUGHT (today: 50 caught, 1 fled, 9 stops)",
            today + " 09:00:00  Pokémon CAUGHT (today: 1 caught, 0 fled, 0 stops)",
            today + " 09:30:00  spun a stop (today: 6 caught, 2 fled, 30 stops)",
            today + " 10:00:00  battle: battle 2 done: win (today: 6 caught, 2 fled, 31 stops, 2 won, 1 lost)",
            today + " 10:05:00  nothing was counted on this line",
            "a line of a crash, with no date",
        )
        self.assertEqual(self.json("GET", "/v1/bot")[1]["today"],
                         {"caught": 6, "fled": 2, "stops": 31, "won": 2, "lost": 1, "day": today})

    def test_the_counters_of_today_begin_at_nothing(self):
        today = time.strftime("%Y-%m-%d")
        nothing = {"caught": 0, "fled": 0, "stops": 0, "won": 0, "lost": 0, "day": today}
        self.install()
        #  No log, a log of an older day, an empty log: nothing is counted yet, and the agent says so.
        self.assertEqual(self.json("GET", "/v1/bot")[1]["today"], nothing)
        self.write_log("2020-01-01 10:00:00  Pokémon CAUGHT (today: 50 caught, 1 fled, 9 stops)")
        self.assertEqual(self.json("GET", "/v1/bot")[1]["today"], nothing)
        self.write_log()
        self.assertEqual(self.json("GET", "/v1/bot")[1]["today"], nothing)
        #  A counter the agent does not know is left out, and the known ones before it still count.
        self.write_log(today + " 08:00:00  x (today: 3 caught, 7 eggs, 4 stops)")
        self.assertEqual(self.json("GET", "/v1/bot")[1]["today"], dict(nothing, caught=3, stops=4))

    def test_start_sets_what_is_asked_and_keeps_the_rest(self):
        self.install()
        with open(os.path.join(self.home, "gamebot_control.json"), "w", encoding="utf-8") as handle:
            json.dump({"battle": True, "bag_clean": True}, handle)
        status, _ = self.json("POST", "/v1/bot/start", {
            "options": {"spin": True, "catch": False, "gifts_open": False}, "throw_target": "great",
            "daily_time": "06:30", "daily_max_min": 120,
        })
        self.assertEqual(status, 200)
        control = self.control()
        self.assertEqual(control["spin"], True)
        self.assertEqual(control["catch"], False)
        self.assertEqual(control["throw_target"], "great")
        self.assertEqual(control["daily_time"], "06:30")
        self.assertEqual(control["daily_max_min"], 120)
        self.assertEqual((control["battle"], control["bag_clean"]), (True, True), "what was not asked for stays as it was")
        self.assertEqual(self.service_calls(), ["start spin-stop"])
        self.assertTrue(self.json("GET", "/v1/bot")[1]["running"])
        self.assertFalse(os.path.exists(os.path.join(self.home, "gamebot_force.json")), "no daily run unless it is asked for")
        #  Started while it runs: it begins afresh.
        self.assertEqual(self.json("POST", "/v1/bot/start", {"options": {"spin": False}})[0], 200)
        self.assertEqual(self.service_calls(), ["start spin-stop", "restart spin-stop"])

    def test_the_daily_run_can_begin_at_once(self):
        self.install()
        self.assertEqual(self.json("POST", "/v1/bot/start", {"options": {"daily_cycle": True}, "daily_now": True})[0], 200)
        self.assertTrue(os.path.exists(os.path.join(self.home, "gamebot_force.json")))

    def test_what_is_asked_is_checked_before_anything_is_written(self):
        self.install()
        for body in (
            {"options": {"battle": "yes"}},
            {"options": {"tea_party": True}},                    #  not an option of the bot
            {"battle_app": "com.example.other"},
            {"battle_app": 5},
            {"battle_league": ""},
            {"battle_league": "Great League; rm -rf /"},
            {"battle_league": "x" * 41},
            {"battle_count": 0},
            {"battle_count": 51},
            {"battle_count": "5"},
            {"options": {"spin": "yes"}},
            {"options": {"spin": 1}},
            {"options": ["spin"]},
            {"throw_target": "perfect"},
            {"daily_time": "25:00"},
            {"daily_time": "8:00"},
            {"daily_time": 800},
            {"daily_max_min": 3},
            {"daily_max_min": 2000},
            {"daily_max_min": "60"},
        ):
            status, answer = self.json("POST", "/v1/bot/start", body)
            self.assertEqual(status, 400, body)
            self.assertIn("error", answer)
        self.assertFalse(os.path.exists(os.path.join(self.home, "gamebot_control.json")))
        self.assertEqual(self.service_calls(), [])

    def test_the_battles_of_today_are_counted_from_the_log(self):
        self.install()
        today = time.strftime("%Y-%m-%d")
        yesterday = time.strftime("%Y-%m-%d", time.localtime(time.time() - 86400))
        with open(os.path.join(self.home, "spin.log"), "w", encoding="utf-8") as handle:
            handle.write(yesterday + " 21:00:00  battle: battle 1 done: win\n")
            handle.write(today + " 09:00:00  battle: 3 battle(s) in 'Great League' with A, B, C\n")
            handle.write(today + " 09:05:10  battle: battle 1 done: win\n")
            handle.write(today + " 09:11:40  battle: battle 2 done: loss (given up)\n")
            handle.write(today + " 09:19:02  battle: battle 3 done: loss\n")
            handle.write(today + " 09:20:00  nothing to do with it\n")
        battles = self.json("GET", "/v1/bot")[1]["battles"]
        self.assertEqual((battles["won"], battles["lost"]), (1, 2))
        self.assertEqual([(b["time"], b["league"], b["result"], b["gave_up"]) for b in battles["list"]],
                         [("09:05", "Great League", "win", False), ("09:11", "Great League", "loss", True),
                          ("09:19", "Great League", "loss", False)])
        #  'Reset' in the bot's web interface: counted from that moment on.
        with open(os.path.join(self.home, "battle_count_reset.json"), "w", encoding="utf-8") as handle:
            json.dump({"at": today + " 09:10:00"}, handle)
        battles = self.json("GET", "/v1/bot")[1]["battles"]
        self.assertEqual((battles["won"], battles["lost"]), (0, 2))

    def test_the_battle_settings_are_written(self):
        self.install()
        status, _ = self.json("POST", "/v1/bot/start", {
            "options": {"battle": True, "battle_give_up": False, "teams_weekly": True},
            "battle_app": "com.nianticlabs.pokemongo.ares", "battle_league": " Ultra League ", "battle_count": 12,
        })
        self.assertEqual(status, 200)
        control = self.control()
        self.assertEqual((control["battle"], control["battle_give_up"], control["teams_weekly"]), (True, False, True))
        self.assertEqual((control["battle_app"], control["battle_league"], control["battle_count"]),
                         ("com.nianticlabs.pokemongo.ares", "Ultra League", 12))
        state = self.json("GET", "/v1/bot")[1]
        self.assertEqual((state["battle_league"], state["battle_count"]), ("Ultra League", 12))

    def test_the_tests_of_the_bot_are_listed(self):
        self.assertEqual(self.json("GET", "/v1/bot/tests")[1]["tests"], [], "no chapters.py: no tests")
        self.install_with_tests()
        tests = self.json("GET", "/v1/bot/tests")[1]["tests"]
        keys = [test["key"] for test in tests]
        for key in ("screen", "battle_set", "battle_one", "refresh", "scan_new", "rocket", "bag", "storage"):
            self.assertIn(key, keys)
        self.assertTrue(all(test["title"] and test["group"] for test in tests))

    def wait_for_test(self, running):
        until = time.time() + 15
        while time.time() < until:
            test = self.json("GET", "/v1/bot")[1]["test"]
            if test["running"] == running:
                return test
            time.sleep(0.05)
        self.fail("the test did not %s" % ("start" if running else "end"))

    def wait_for_the_test_to_begin(self):
        """The fake gamebot.py says "begins" once it is ready to be stopped (its handler of the stop is there): under a heavy load Python takes a while to
        start, and a stop before that ends it without a word."""
        until = time.time() + 30
        while time.time() < until:
            try:
                with open(os.path.join(self.home, "spin.log"), encoding="utf-8") as handle:
                    if "begins" in handle.read():
                        return
            except OSError:
                pass
            time.sleep(0.05)
        self.fail("the test did not begin")

    def test_a_part_of_the_bot_runs_on_its_own(self):
        self.install_with_tests()
        os.environ["FAKE_SYSTEMCTL_STATE"] = os.path.join(self.home, "service-state")
        self.assertEqual(self.json("POST", "/v1/bot/start", {})[0], 200)        #  the bot runs...
        self.assertTrue(self.json("GET", "/v1/bot")[1]["running"])
        status, _ = self.json("POST", "/v1/bot/test", {
            "key": "battle_set", "options": {"battle": True, "spin": False}, "battle_league": "Great League", "battle_count": 3,
        })
        self.assertEqual(status, 200)
        test = self.wait_for_test(False)
        self.assertEqual((test["key"], test["ok"], test["result"]), ("battle_set", True, "all fine"))
        self.assertTrue(test["title"])
        self.assertEqual(self.service_calls()[-1], "stop spin-stop", "...and is stopped for the test")
        self.assertFalse(self.json("GET", "/v1/bot")[1]["running"])
        control = self.control()
        self.assertEqual((control["battle"], control["spin"], control["battle_count"]), (True, False, 3))
        with open(os.path.join(self.home, "test-calls"), encoding="utf-8") as handle:
            self.assertEqual(handle.read().split("\n")[:-1], ["chapter battle_set"])

    def test_a_test_that_dies_says_what_it_said(self):
        self.install_with_tests()
        os.environ["FAKE_TEST_CRASH"] = "1"
        self.addCleanup(lambda: os.environ.pop("FAKE_TEST_CRASH", None))
        self.assertEqual(self.json("POST", "/v1/bot/test", {"key": "screen"})[0], 200)
        test = self.wait_for_test(False)
        self.assertFalse(test["ok"])
        self.assertIn("ended without a result (exit code 3)", test["result"])
        self.assertIn("no module named cv2", test["result"])

    def test_a_test_can_be_stopped_and_keeps_the_bot_off(self):
        self.install_with_tests()
        os.environ["FAKE_TEST_HANG"] = "1"
        self.addCleanup(lambda: os.environ.pop("FAKE_TEST_HANG", None))
        self.assertEqual(self.json("POST", "/v1/bot/test", {"key": "scan"})[0], 200)
        self.assertTrue(self.wait_for_test(True)["running"])
        self.wait_for_the_test_to_begin()
        #  While it runs, no second one and no bot: they would fight over the phone.
        status, answer = self.json("POST", "/v1/bot/test", {"key": "screen"})
        self.assertEqual(status, 409)
        self.assertIn("running already", answer["error"])
        status, answer = self.json("POST", "/v1/bot/start", {})
        self.assertEqual(status, 409)
        self.assertIn("stop it first", answer["error"])
        self.assertEqual(self.json("POST", "/v1/bot/test/stop")[0], 200)
        test = self.wait_for_test(False)
        self.assertEqual(test["key"], "scan")
        if os.name == "posix":
            self.assertEqual((test["ok"], test["result"]), (True, "stopped"), "it says so before it goes")
        else:
            self.assertFalse(test["ok"], "on Windows it is ended at once, without a word")
        self.assertEqual(self.json("POST", "/v1/bot/start", {})[0], 200)

    def test_stop_also_ends_a_test(self):
        self.install_with_tests()
        os.environ["FAKE_TEST_HANG"] = "1"
        self.addCleanup(lambda: os.environ.pop("FAKE_TEST_HANG", None))
        self.json("POST", "/v1/bot/test", {"key": "scan_new"})
        self.wait_for_test(True)
        self.assertEqual(self.json("POST", "/v1/bot/stop")[0], 200)
        self.assertFalse(self.json("GET", "/v1/bot")[1]["test"]["running"])

    def test_a_test_is_checked_before_anything_happens(self):
        self.install_with_tests()
        for body in ({}, {"key": 5}, {"key": "Screen"}, {"key": "screen; ls"}, {"key": "no_such_test"},
                     {"key": "screen", "battle_count": 99}, {"key": "screen", "options": {"nope": True}}):
            status, answer = self.json("POST", "/v1/bot/test", body)
            self.assertEqual(status, 400, body)
            self.assertIn("error", answer)
        self.assertFalse(os.path.exists(os.path.join(self.home, "test-calls")))
        self.assertFalse(os.path.exists(os.path.join(self.home, "gamebot_control.json")))
        self.assertEqual(self.service_calls(), [])
        #  Not installed, or an old bot without chapters.py.
        self.assertEqual(self.json("POST", "/v1/bot/test", {"key": "screen"}, token="wrong")[0], 401)
        os.remove(os.path.join(self.home, "chapters.py"))
        status, answer = self.json("POST", "/v1/bot/test", {"key": "screen"})
        self.assertEqual(status, 409)
        self.assertIn("chapters.py", answer["error"])
        os.remove(os.path.join(self.home, "gamebot.py"))
        self.assertEqual(self.json("POST", "/v1/bot/test", {"key": "screen"})[0], 409)

    def test_stop(self):
        self.install()
        self.json("POST", "/v1/bot/start", {})
        self.assertTrue(self.json("GET", "/v1/bot")[1]["running"])
        self.assertEqual(self.json("POST", "/v1/bot/stop")[0], 200)
        self.assertFalse(self.json("GET", "/v1/bot")[1]["running"])
        self.assertEqual(self.service_calls(), ["start spin-stop", "stop spin-stop"])

    def test_a_service_that_cannot_be_started_is_told_as_it_is(self):
        self.install()
        os.environ["FAKE_SYSTEMCTL_FAIL"] = "1"
        status, answer = self.json("POST", "/v1/bot/start", {})
        self.assertEqual(status, 502)
        self.assertIn("sudoers", answer["error"])
        self.assertEqual(self.json("POST", "/v1/bot/stop")[0], 502)

    def test_the_token_is_needed(self):
        self.assertEqual(self.json("GET", "/v1/bot", token=None)[0], 401)
        self.assertEqual(self.json("POST", "/v1/bot/start", {}, token="wrong")[0], 401)
        self.assertEqual(self.json("POST", "/v1/bot/stop", token=None)[0], 401)


class ShellSessionTest(unittest.TestCase):
    """The taps go through one `adb shell` that stays open: no new adb for every tap."""

    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.log = os.path.join(self.folder.name, "adb.log")
        self.off = os.path.join(self.folder.name, "off")
        os.environ["FAKE_ADB_LOG"] = self.log
        os.environ["FAKE_ADB_FAIL_FILE"] = self.off
        os.environ.pop("FAKE_ADB_FAIL", None)
        self.adb = agent.Adb([sys.executable, FAKE])
        self.adb.session = agent.ShellSession(self.adb, timeout=10)

    def tearDown(self):
        self.adb.session.close()
        for name in ("FAKE_ADB_LOG", "FAKE_ADB_FAIL_FILE", "FAKE_SHELL_FAIL"):
            os.environ.pop(name, None)
        self.folder.cleanup()

    def calls(self):
        with open(self.log, encoding="utf-8") as handle:
            return [line.rstrip("\n") for line in handle]

    def test_one_shell_for_many_commands(self):
        self.adb.quick("input", "keyevent", 4)
        first = self.adb.session.process
        self.adb.quick("input", "swipe", 1, 2, 3, 4, 100)
        self.adb.quick("input swipe 1 2 3 4 100; input swipe 5 6 7 8 200")
        self.assertIs(self.adb.session.process, first, "the same shell every time")
        self.assertEqual(self.calls(), ["shell input keyevent 4", "shell input swipe 1 2 3 4 100",
                                        "shell input swipe 1 2 3 4 100; input swipe 5 6 7 8 200"])

    def test_a_command_that_fails_is_an_error(self):
        os.environ["FAKE_SHELL_FAIL"] = "input keyevent 66"
        with self.assertRaises(agent.AgentError) as caught:
            self.adb.quick("input", "keyevent", 66)
        self.assertEqual(caught.exception.status, 502)
        self.assertIn("the command failed", caught.exception.message)
        self.adb.quick("input", "keyevent", 4)                     # the shell goes on
        self.assertEqual(self.calls()[-1], "shell input keyevent 4")

    def test_a_phone_that_goes_off_and_comes_back(self):
        self.adb.quick("input", "keyevent", 4)
        open(self.off, "w").close()
        with self.assertRaises(agent.AgentError) as caught:
            self.adb.quick("input", "keyevent", 66)
        self.assertIn("device offline", caught.exception.message)
        self.assertEqual(self.calls(), ["shell input keyevent 4"], "the tap was not done, and not tried twice")
        os.remove(self.off)
        self.adb.quick("input", "keyevent", 66)                    # a new shell
        self.assertEqual(self.calls(), ["shell input keyevent 4", "shell input keyevent 66"])

    def test_a_busy_shell_lets_a_command_go_the_old_way(self):
        self.adb.quick("input", "keyevent", 4)
        with self.adb.session.lock:
            self.adb.quick("input", "keyevent", 3)
        self.assertEqual(self.calls(), ["shell input keyevent 4", "shell input keyevent 3"])

    def test_it_is_faster(self):
        """Not a measure of a real phone: only that the shell that stays open is not slower."""
        self.adb.quick("input", "keyevent", 0)
        start = time.monotonic()
        for _ in range(5):
            self.adb.quick("input", "keyevent", 0)
        kept = time.monotonic() - start
        start = time.monotonic()
        for _ in range(5):
            self.adb.run("shell", "input", "keyevent", 0)
        fresh = time.monotonic() - start
        self.assertLess(kept, fresh)


    def test_measure(self):
        import io
        text = io.StringIO()
        result = agent.measure(self.adb, count=3, out=text)
        self.assertLess(result["kept_shell"]["middle"], result["new_shell"]["middle"])
        self.assertIn("A tap waits", text.getvalue())
        self.assertEqual(set(self.calls()), {"shell input keyevent 0"})


class NoDelayTest(unittest.TestCase):
    def test_answers_are_not_held_back(self):
        """TCP_NODELAY on every connection: the last piece of an answer is not held back for an acknowledgement."""
        running = Running()
        self.addCleanup(running.close)
        handler = running.server.RequestHandlerClass
        self.assertTrue(handler.disable_nagle_algorithm)
        self.assertEqual(running.ask("GET", "/v1/info")[0], 200)


class AgentFailTest(unittest.TestCase):
    def test_a_phone_that_is_off_is_told_as_it_is(self):
        running = Running(fail=True)
        self.addCleanup(running.close)
        status, data, _ = running.ask("GET", "/v1/screen")
        self.assertEqual(status, 502)
        self.assertIn("device offline", json.loads(data.decode())["error"])
        status, data, _ = running.ask("POST", "/v1/tap", {"x": 1, "y": 1})
        self.assertEqual(status, 502)


class UsbRepairTest(unittest.TestCase):
    """adb without permission for the phone: the agent puts the udev rule in place itself and tries once more."""

    def test_the_command_is_tried_again_after_the_repair(self):
        with tempfile.TemporaryDirectory() as folder:
            state = os.path.join(folder, "repaired")
            script = os.path.join(folder, "adb.py")
            with open(script, "w") as handle:
                handle.write("import os, sys\n"
                             "if not os.path.exists(%r):\n"
                             "    sys.stderr.write('adb: insufficient permissions for device: missing udev rules?')\n"
                             "    sys.exit(1)\n"
                             "print('Pixel')\n" % state)
            adb = agent.Adb([sys.executable, script])
            calls = []

            def repair():
                calls.append(1)
                open(state, "w").close()
                return True
            adb.repair = repair
            self.assertEqual(adb.run("shell", "getprop").strip(), "Pixel")
            self.assertEqual(len(calls), 1)

    def test_no_repair_no_retry(self):
        with tempfile.TemporaryDirectory() as folder:
            script = os.path.join(folder, "adb.py")
            with open(script, "w") as handle:
                handle.write("import sys\nsys.stderr.write('no permissions (user in plugdev group)')\nsys.exit(1)\n")
            adb = agent.Adb([sys.executable, script])
            adb.repair = lambda: False
            with self.assertRaises(agent.AgentError) as caught:
                adb.run("devices")
            self.assertIn("permissions", caught.exception.message)

    @unittest.skipUnless(os.name == "posix", "needs a shell")
    def test_the_repair_writes_the_rule_and_starts_adb_again(self):
        with tempfile.TemporaryDirectory() as folder:
            log = os.path.join(folder, "log")
            tool = os.path.join(folder, "tool.py")
            with open(tool, "w") as handle:
                handle.write("import sys\ndata = sys.stdin.read() if 'tee' in sys.argv else ''\n"
                             "open(%r, 'a').write(' '.join(sys.argv[1:]) + '|' + data + '\\n')\n" % log)
            now = [100.0]
            repair = agent.UsbRepair(adb_command=[sys.executable, tool, "adb"], sudo=[sys.executable, tool, "sudo"],
                                     rule_file="/rules/51.rules", clock=lambda: now[0])
            self.assertTrue(repair())
            with open(log) as handle:
                lines = handle.read().splitlines()
            self.assertTrue(lines[0].startswith("sudo tee /rules/51.rules|SUBSYSTEM==\"usb\""), lines[0])
            self.assertIn('ENV{ID_USB_INTERFACES}=="*:ff4201:*"', lines[0])
            self.assertIn("sudo udevadm control --reload-rules|", lines)
            self.assertIn("adb kill-server|", lines)
            self.assertIn("adb start-server|", lines)
            self.assertFalse(repair(), "not again within a minute")
            now[0] += 61
            self.assertTrue(repair())

    def test_a_service_of_root_writes_the_rule_when_it_is_there(self):
        with tempfile.TemporaryDirectory() as folder:
            log = os.path.join(folder, "log")
            tool = os.path.join(folder, "tool.py")
            with open(tool, "w") as handle:
                handle.write("import sys\nopen(%r, 'a').write(' '.join(sys.argv[1:]) + '\\n')\n" % log)
            open(os.path.join(folder, agent.USB_SERVICE), "w").close()
            repair = agent.UsbRepair(adb_command=[sys.executable, tool, "adb"], sudo=[sys.executable, tool, "sudo"],
                                     service_folder=folder)
            self.assertTrue(repair())
            with open(log) as handle:
                lines = handle.read().splitlines()
            self.assertEqual(lines[0], "sudo /usr/bin/systemctl start " + agent.USB_SERVICE, "no tee or udevadm as root")
            self.assertIn("adb kill-server", lines)

    def test_the_service_writes_the_same_rule(self):
        with open(os.path.join(os.path.dirname(HERE), "aiplaysall-usb.sh"), encoding="utf-8") as handle:
            self.assertIn(agent.UDEV_RULE.strip(), handle.read())

    def test_the_installer_writes_the_same_rule(self):
        with open(os.path.join(os.path.dirname(HERE), "install-agent.sh"), encoding="utf-8") as handle:
            self.assertIn(agent.UDEV_RULE.strip(), handle.read())


class InstallerTest(unittest.TestCase):
    """install-agent.sh: the rule for sudo must be for what the agent runs, and nothing else."""

    def script(self):
        with open(os.path.join(os.path.dirname(HERE), "install-agent.sh"), encoding="utf-8") as handle:
            return handle.read()

    def test_the_sudo_rule_is_what_the_agent_runs(self):
        text = self.script()
        rule = [line for line in text.splitlines() if line.startswith("RULE=")]
        self.assertEqual(len(rule), 1)
        for action in ("start", "stop", "restart"):
            self.assertIn("/usr/bin/systemctl %s %s" % (action, agent.BOT_SERVICE), rule[0])
        self.assertEqual(rule[0].count("/usr/bin/systemctl"), 3, "no other command")
        self.assertEqual(agent.Bot().systemctl[:3], ["sudo", "-n", "/usr/bin/systemctl"], "that is how the agent calls it")
        self.assertIn("visudo -cf", text, "the rule is checked before it is installed")
        #  With the services of root: exactly the two commands the agent runs, nothing with an argument of its own.
        more = [line.strip() for line in text.splitlines() if line.strip().startswith('RULE="$RULE')]
        self.assertEqual(more, ['RULE="$RULE, /usr/bin/systemctl start --no-block %s, /usr/bin/systemctl start %s"'
                                % (agent.UPDATE_SERVICE, agent.USB_SERVICE)])
        self.assertEqual(agent.Updater().start_command + ["start", "--no-block", agent.UPDATE_SERVICE],
                         ["sudo", "-n", "/usr/bin/systemctl", "start", "--no-block", agent.UPDATE_SERVICE])

    def test_no_sudo_for_everything(self):
        text = self.script()
        self.assertNotIn("NOPASSWD: ALL\n", text.replace("NOPASSWD: ALL\" in", ""))
        self.assertIn("# AIPlaysAll: sudo asks for the password now", text, "an old line becomes a comment")
        self.assertIn("passwd -S", text, "only for a user with a password, so that sudo still works")
        self.assertIn('ExecStart=/bin/bash $REPO/Mobile/agent/aiplaysall-update.sh', text, "root runs root's clone")

    @unittest.skipUnless(os.name == "posix", "needs a shell")
    def test_the_update_reads_only_a_commit(self):
        import subprocess
        path = os.path.join(os.path.dirname(HERE), "aiplaysall-update.sh")
        done = subprocess.run(["bash", "-n", path], capture_output=True)
        self.assertEqual(done.returncode, 0, done.stderr.decode())
        with open(path, encoding="utf-8") as handle:
            text = handle.read()
        self.assertIn("^[0-9a-f]{40}$", text)
        self.assertIn('sudo -u "$U" -H timeout 5 head -c 40', text, "the file of the user is read as the user")
        self.assertTrue(text.rstrip().endswith("exit $?") and "main(){" in text, "read whole before git changes it")
        self.assertIn("/compare/$COMMIT...main", text, "only a commit of main runs as root (GitHub also hands out the commits of forks)")
        self.assertIn('[ "$STATUS" != ahead ] && [ "$STATUS" != identical ]', text)

    def test_root_changes_no_file_of_the_user(self):
        text = self.script()
        self.assertIn('as_user chmod 755 "$TARGET/aiplaysall_agent.py"', text)
        self.assertNotIn('\nchmod 755 "$TARGET', text)

    def test_checks_take_no_newline_at_the_end(self):
        for check in (agent.TEXT_ALLOWED, agent.APP_PACKAGE, agent.BOT_CHAPTER_KEY, agent.BOT_DAILY_TIME,
                      agent.BOT_BATTLE_APP, agent.BOT_BATTLE_LEAGUE, agent.SCRCPY_VERSION):
            good = {agent.TEXT_ALLOWED: "abc", agent.APP_PACKAGE: GAME, agent.BOT_CHAPTER_KEY: "spin",
                    agent.BOT_DAILY_TIME: "08:30", agent.BOT_BATTLE_APP: GAME, agent.BOT_BATTLE_LEAGUE: "Great League",
                    agent.SCRCPY_VERSION: "3.3.3"}[check]
            self.assertTrue(check.match(good), good)
            self.assertFalse(check.match(good + "\n"), check.pattern)

    def test_adb_may_use_the_phone(self):
        text = self.script()
        self.assertIn("/etc/udev/rules.d/51-aiplaysall-adb.rules", text, "without a udev rule adb has no permission for the phone")
        self.assertIn('ID_USB_INTERFACES}=="*:ff4201:*"', text, "any phone with an adb interface")
        self.assertIn("udevadm control --reload-rules", text)
        self.assertIn("adb kill-server", text, "the adb server is started again with the rule")

    def test_running_it_again_updates_the_agent(self):
        text = self.script()
        self.assertIn("systemctl restart aiplaysall-agent", text, "an agent that runs already is started again with the new file")

    @unittest.skipUnless(os.name == "posix", "needs a shell")
    def test_the_script_is_a_script(self):
        import subprocess
        done = subprocess.run(["bash", "-n", os.path.join(os.path.dirname(HERE), "install-agent.sh")], capture_output=True)
        self.assertEqual(done.returncode, 0, done.stderr.decode())


class TokenTest(unittest.TestCase):
    def test_the_token_is_made_once_and_kept(self):
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, "sub", "token")
            first = agent.read_or_make_token(path)
            self.assertGreaterEqual(len(first), 32)
            self.assertEqual(agent.read_or_make_token(path), first)
            if os.name == "posix":
                self.assertEqual(os.stat(path).st_mode & 0o077, 0)


class ArgumentTest(unittest.TestCase):
    def test_a_display_is_asked_for(self):
        calls = []

        class Recording(agent.Adb):
            def run(self, *args, binary=False):
                calls.append(" ".join(str(a) for a in args))
                return b"\x89PNG\r\n\x1a\n" if binary else ""

        agent.Phone(Recording(), display="4").screen()
        self.assertEqual(calls, ["exec-out screencap -d 4 -p"])


if __name__ == "__main__":
    unittest.main()
