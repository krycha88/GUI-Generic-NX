"""Optional browser integration checks; see README.md for authorization switches."""
import argparse
import os
import time
from urllib.parse import urlencode, urlparse


def require(condition, message):
    if not condition:
        raise AssertionError(message)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--device", required=True, help="Device origin, e.g. http://192.168.1.41")
    parser.add_argument("--write", action="store_true", help="Allow POST tests and temporary LED change")
    parser.add_argument("--restart", action="store_true", help="Allow restart and persistence check (requires --write)")
    parser.add_argument("--timeout", type=float, default=90, help="Restart recovery timeout in seconds")
    args = parser.parse_args()
    origin = args.device.rstrip("/")
    parsed = urlparse(origin)
    require(parsed.scheme in ("http", "https") and parsed.hostname and
            parsed.path in ("", "/") and not parsed.query and not parsed.fragment and
            not parsed.username, "--device must be an HTTP(S) origin without credentials")
    require(not args.restart or args.write, "--restart requires --write")
    require(args.timeout > 0, "--timeout must be positive")
    from playwright.sync_api import sync_playwright

    with sync_playwright() as playwright:
        browser = playwright.chromium.launch()
        credentials = None
        if os.environ.get("SUPLA_TEST_USER"):
            credentials = {"username": os.environ["SUPLA_TEST_USER"],
                           "password": os.environ.get("SUPLA_TEST_PASSWORD", "")}
        context = browser.new_context(http_credentials=credentials)
        page = context.new_page()
        pages = ["/wifi", "/supla", "/mqtt", "/additional", "/gpio"]

        def visit(path):
            response = page.goto(origin + path, wait_until="load", timeout=15000)
            require(response and response.status == 200, "GET failed: " + path)

        def values():
            # Do not retain passwords or certificate text in test snapshots.
            return page.locator("#cfgform").evaluate("""form => Array.from(form.elements)
                .filter(e => e.name && !e.disabled && !e.name.startsWith('_settings_') &&
                    !['csrf','rbt','channel'].includes(e.name) && e.type !== 'password' &&
                    e.tagName !== 'TEXTAREA' && !['submit','button'].includes(e.type))
                .map(e => [e.name, ['checkbox','radio'].includes(e.type) ? e.checked : e.value])""")

        def fields():
            return page.locator("#cfgform").evaluate("form => Array.from(new FormData(form).entries())")

        def post(path, data, expected):
            response = context.request.post(origin + path, data=urlencode(data),
                headers={"Content-Type": "application/x-www-form-urlencoded"},
                max_redirects=0, timeout=15000)
            require(response.status == expected, "Unexpected POST status for " + path +
                    ": " + str(response.status))

        def snapshots(paths):
            result = {}
            for path in paths:
                visit(path)
                result[path] = values()
            return result

        try:
            visit("/")
            links = page.locator("a[href]").evaluate_all("els => els.map(e => e.getAttribute('href'))")
            if "/ethernet" in links:
                pages.append("/ethernet")
            if "/hvac" in links:
                visit("/hvac")
                if page.locator("#cfgform").count():
                    channel = page.locator('#cfgform input[name="channel"]').input_value()
                    pages.append("/hvac?channel=" + channel)
                    for href in page.locator('a[href^="/hvac?channel="]').evaluate_all(
                            "els => els.map(e => e.getAttribute('href'))"):
                        if href not in pages:
                            pages.append(href)
            baseline = {}
            for path in pages:
                visit(path)
                form = page.locator("#cfgform")
                require(form.count() == 1, "Expected one settings form: " + path)
                require(form.locator('button[type="submit"]').count() == 1,
                        "Expected one SAVE button: " + path)
                require(form.locator('input[name="csrf"]').input_value(), "Missing CSRF: " + path)
                require(form.locator('input[name^="_settings_"]').count() > 0,
                        "Missing field markers: " + path)
                baseline[path] = values()
            print("PASS: GET, form layout and markers (" + str(len(pages)) + " pages)")
            if not args.write:
                return

            visit("/additional")
            original = fields()
            for label, data in (
                ("foreign field", original + [("protocol_supla", "0")]),
                ("duplicate field", original + [("rbt", "0")]),
                ("invalid CSRF", [(key, "invalid" if key == "csrf" else value) for key, value in original]),
                ("missing marker", [(key, value) for key, value in original if not key.startswith("_settings_")]),
                ("missing required control", [(key, value) for key, value in original if key != "led"]),
            ):
                require(any(key == "led" for key, value in original), "Missing LED control")
                post("/additional", data, 400)
                require(snapshots(pages) == baseline, "Rejected request changed visible settings: " + label)
                print("PASS: rejected " + label + "; visible settings unchanged")

            visit("/additional")
            led = page.locator('#cfgform select[name="led"]')
            initial = led.input_value()
            options = led.locator("option").evaluate_all("els => els.map(e => e.value)")
            changed = next(value for value in options if value != initial)
            restore_needed = False
            try:
                led.select_option(changed)
                restore_needed = True
                # Exercise the real browser submit, including unchecked checkboxes.
                with page.expect_response(lambda response: response.request.method == "POST" and
                        urlparse(response.url).path == "/additional") as saved:
                    page.locator('#cfgform button[type="submit"]').click()
                require(saved.value.status == 303, "Browser SAVE failed")
                expected = {path: list(items) for path, items in baseline.items()}
                expected["/additional"] = [[key, changed if key == "led" else value]
                                           for key, value in baseline["/additional"]]
                require(snapshots(pages) == expected, "SAVE changed unexpected visible settings")
                print("PASS: browser SAVE, checkbox preservation and page isolation")
                if args.restart:
                    visit("/")
                    restart = page.locator('button[name="rbt"][value="1"]')
                    require(restart.count() == 1, "Missing restart button")
                    token = restart.locator("xpath=..").locator('input[name="csrf"]').input_value()
                    post("/", [("csrf", token), ("rbt", "1")], 303)
                    deadline = time.monotonic() + args.timeout
                    offline = False
                    recovered = False
                    while time.monotonic() < deadline:
                        try:
                            response = context.request.get(origin + "/additional", timeout=1500)
                            online = response.status == 200
                        except Exception:
                            online = False
                        if not online:
                            offline = True
                        elif offline:
                            recovered = True
                            break
                        time.sleep(0.2)
                    require(recovered, "Restart outage/recovery was not observed; persistence unverified")
                    require(snapshots(pages) == expected, "Visible settings changed after restart")
                    print("PASS: observed restart, recovery and LED persistence")
            finally:
                if restore_needed:
                    try:
                        visit("/additional")
                        post("/additional", [(key, initial if key == "led" else value)
                                             for key, value in fields()], 303)
                        require(snapshots(pages) == baseline, "Restored visible settings differ")
                        print("PASS: original visible settings restored")
                    except Exception as error:
                        raise RuntimeError("RESTORE FAILED: manually restore Status LED to " + initial) from error
        finally:
            context.close()
            browser.close()


if __name__ == "__main__":
    main()
