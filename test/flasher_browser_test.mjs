// Opens the web flasher in headless Chromium.
//
//   node test/flasher_browser_test.mjs SITE                          the pages alone
//   node test/flasher_browser_test.mjs SITE SSID_FILE PASSWORD_FILE  installs on the board, too
//
// SITE comes from build_flasher.py. Needs playwright-core and its Chromium, see docs/release.md.
// The board replaces the port that Chrome would offer, everything else is what users run. The
// installation erases the board. Name and password never appear in the output or in a picture.
// Pictures: .pio/screenshots/flasher-*.png

import assert from "node:assert/strict";
import { spawn } from "node:child_process";
import { createServer } from "node:http";
import { readFile } from "node:fs/promises";
import { createInterface } from "node:readline";
import { createRequire } from "node:module";
import path from "node:path";

const root = path.join(import.meta.dirname, "..");
const { chromium } = createRequire(path.join(process.cwd(), "_"))(
  process.env.PLAYWRIGHT ?? "playwright-core",
);
const [siteArgument, ...secretFiles] = process.argv.slice(2);
const site = path.resolve(siteArgument);
const started = Date.now();
const done = (what) => console.log(`${((Date.now() - started) / 1000).toFixed(1)} s  ${what}`);

// Below a path, as on GitHub Pages
const kinds = { html: "text/html", js: "text/javascript", css: "text/css", json: "application/json",
  svg: "image/svg+xml", png: "image/png", txt: "text/plain" };
const missing = [];
const server = createServer(async (request, response) => {
  const name = new URL(request.url, "http://x").pathname.replace(/^\/tonnenticker\//, "").replace(/(^|\/)$/, "$1index.html");
  try {
    const content = await readFile(path.join(site, name));
    response.setHeader("Content-Type", kinds[name.split(".").pop()] ?? "application/octet-stream");
    response.end(content);
  } catch {
    missing.push(name);
    response.writeHead(404).end();
  }
}).listen(0, "127.0.0.1");
await new Promise((resolve) => server.once("listening", resolve));
const address = `http://127.0.0.1:${server.address().port}/tonnenticker/`;

const browser = await chromium.launch({ channel: "chromium" });
const picture = (page, name, options) =>
  page.screenshot({ path: path.join(root, `.pio/screenshots/flasher-${name}.png`), ...options });

async function openPage(name, { width = 1100, height = 900, prepare } = {}) {
  const page = await browser.newPage({ viewport: { width, height } });
  page.on("request", (request) =>
    assert.ok(/^(http:\/\/127\.0\.0\.1:|data:|blob:)/.test(request.url()), `Loads ${request.url()}`));
  // ESP Web Tools gives up loudly on a device without Improv, which is fine before the first
  // installation.
  page.on("pageerror", (error) => {
    if (!String(error.message).startsWith("Error fetching current state")) throw error;
  });
  if (prepare) await prepare(page);
  await page.goto(address + name);
  await page.waitForLoadState("networkidle");
  return page;
}

for (const [name, button, notice] of [
  ["", "Gerät verbinden", "Dieser Browser kann nicht"],
  ["en/", "Connect device", "This browser cannot"],
]) {
  const language = name ? "en" : "de";
  for (const width of [1100, 360]) {
    const page = await openPage(name, { width });
    assert.ok(await page.getByRole("button", { name: button }).isVisible());
    assert.ok(!(await page.getByText(notice).isVisible()));
    assert.ok(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth), "too wide");
    assert.ok(await page.evaluate(() => document.fonts.check("600 20px Barlow")));
    assert.ok(!(await page.content()).includes("{{"));
    for (const summary of await page.locator("summary").all()) await summary.click();
    await picture(page, `${language}-${width}`, { fullPage: true });
    for (const link of await page.locator("a[href]").all()) {
      const target = new URL(await link.getAttribute("href"), page.url());
      if (target.href.startsWith(address)) assert.equal((await fetch(target)).status, 200, target.href);
    }
    await page.close();
  }
  const page = await openPage(name, {
    prepare: (page) => page.addInitScript(() => {
      delete Navigator.prototype.serial;
      delete Navigator.prototype.usb;
    }),
  });
  assert.ok(await page.getByText(notice).isVisible());
  assert.ok(!(await page.getByRole("button", { name: button }).isVisible()));
  await page.close();
}
assert.deepEqual(missing, []);
done("both pages work, load nothing from elsewhere and explain an unsupported browser");

if (secretFiles.length === 2) await installOnBoard();
await browser.close();
server.close();

async function installOnBoard() {
  const [ssid, password] = await Promise.all(
    secretFiles.map(async (name) => (await readFile(name, "utf8")).replace(/[\r\n]+$/, "")));
  const bridge = spawn(process.env.PYTHON ?? "python3", [path.join(root, "test/serial_bridge.py")],
    { stdio: ["pipe", "pipe", "inherit"] });
  const received = [];
  let wake = () => {};
  createInterface({ input: bridge.stdout }).on("line", (line) => { received.push(line); wake(); });
  const send = (request) => bridge.stdin.write(JSON.stringify(request) + "\n");

  const usePort = async (page) => {
    await page.exposeFunction("boardSend", send);
    await page.exposeFunction("boardRead", async () => {
      if (!received.length) await Promise.race([
        new Promise((resolve) => { wake = resolve; }), new Promise((r) => setTimeout(r, 200))]);
      return received.splice(0);
    });
    await page.addInitScript(() => {
      const toBytes = (text) => Uint8Array.from(atob(text), (c) => c.charCodeAt(0));
      class BoardPort extends EventTarget {
        readable = null;
        writable = null;
        async open() {
          await window.boardRead();  // what nobody has listened to is gone
          let open = true;
          this.stop = () => { open = false; };
          const source = () => new ReadableStream({
            pull: async (controller) => {
              while (open) {
                const pieces = await window.boardRead();
                if (!pieces.length) continue;
                for (const piece of pieces) controller.enqueue(toBytes(piece));
                return;
              }
            },
            // Like the real port, which offers a new stream afterwards
            cancel: () => { if (open) this.readable = source(); },
          });
          this.readable = source();
          this.writable = new WritableStream({
            write: (bytes) => window.boardSend({ data: btoa(String.fromCharCode(...bytes)) }),
          });
        }
        async close() {
          this.stop();
          this.readable = this.writable = null;
        }
        setSignals({ dataTerminalReady, requestToSend }) {
          return window.boardSend({ dtr: dataTerminalReady, rts: requestToSend });
        }
        async getSignals() { return {}; }
        getInfo() { return { usbVendorId: 0x1a86, usbProductId: 0x7523 }; }
      }
      const port = new BoardPort();
      Object.defineProperty(navigator, "serial", { value: { requestPort: async () => port,
        getPorts: async () => [port], addEventListener() {}, removeEventListener() {} } });
    });
  };

  const page = await openPage("", { prepare: usePort });
  const manifest = JSON.parse(await readFile(path.join(site, "manifest.json"), "utf8"));
  const dialog = page.locator("ewt-install-dialog");
  const click = async (name, timeout = 15000) => {
    // Items of a list are not buttons for the accessibility tree.
    await dialog.locator("ew-list-item, ew-text-button").filter({ hasText: name }).first()
      .click({ timeout });
  };
  const sees = (text, timeout) =>
    dialog.getByText(text).first().waitFor({ state: "visible", timeout });
  // Playwright does not find the text of this element.
  const seesMessage = async (text, seconds) => {
    for (let waited = 0; waited < seconds * 5; ++waited) {
      const messages = await dialog.locator("ewt-page-message")
        .evaluateAll((all) => all.map((message) => message.label));
      if (messages.includes(text)) return;
      await page.waitForTimeout(200);
    }
    throw new Error(`Did not appear: ${text}`);
  };

  async function waitForInstallation() {
    for (let seconds = 0; seconds < 300; seconds += 5) {
      const { state, message } = await dialog.evaluate((element) => element._installState ?? {});
      if (state === "finished") return seesMessage("Installation complete!", 20);
      if (state === "error") throw new Error(message);
      if (seconds % 20 === 0) done(message ?? "waiting");
      await page.waitForTimeout(5000);
    }
    throw new Error("The installation takes too long.");
  }

  try {
    await page.getByRole("button", { name: "Gerät verbinden" }).click();
    await sees("Logs & Console", 15000);
    await picture(page, "dialog");
    if (await dialog.getByText("Erase User Data").count()) {
      await click("Erase User Data");
      await sees("Do you want to reset your device", 5000);
      await click("Erase User Data");
    } else {
      await click(/Install|Update/);
      await page.waitForTimeout(500);
      if (await dialog.locator("ew-checkbox").count()) {
        await dialog.locator("ew-checkbox").click();
        await picture(page, "erase");
        await click("Next");
      }
      await click("Install");
    }
    done("installing at 115200 baud");
    await waitForInstallation();
    done("installed by the browser");
    await picture(page, "complete");
    await click("Next", 30000);

    if (!(await dialog.locator("ew-filled-select").count())) {
      await page.waitForTimeout(500);
      if (await dialog.getByText("Connect to Wi-Fi").count()) await click("Connect to Wi-Fi");
    }
    await dialog.locator("ew-filled-select").waitFor({ timeout: 40000 });
    // No pictures from here on: the names of the neighbours' networks are visible.
    const options = dialog.locator("ew-select-option");
    const names = await options.evaluateAll((all) => all.map((option) => option.value));
    assert.ok(names.includes(ssid), "The network is not in the list.");
    done(`${names.length - 1} networks offered, ours is one of them`);
    await dialog.locator("ew-filled-select").evaluate((select, index) => {
      select.selectIndex(index);
      select.dispatchEvent(new Event("change", { bubbles: true }));
    }, names.indexOf(ssid));

    const field = dialog.locator("ew-filled-text-field[name=password]");
    await field.waitFor();
    const enter = async (text) => {
      await field.evaluate((element, value) => { element.value = value; }, text);
      await click("Connect");
    };
    await enter("test-xxxxx");
    await sees("Unable to connect", 45000);
    await page.waitForTimeout(3000);
    await sees("Unable to connect", 100);  // long enough to read
    done("wrong password explained");
    await field.waitFor();
    await enter(password);
    await seesMessage("Device connected to the network!", 45);
    done("WiFi connected by the browser");
    await click(/Continue|Skip/);
    await sees("Change Wi-Fi", 5000);
    await sees(manifest.version, 5000);
    await picture(page, "finished");
    done(`the window shows version ${manifest.version} and offers another network`);
  } catch (error) {
    // The message of a failed step can quote the page.
    let text = String(error.message);
    for (const secret of [ssid, password]) text = text.replaceAll(secret, "***");
    console.log(`Failed: ${text.split("\n")[0]}`);
    process.exitCode = 1;
  } finally {
    bridge.stdin.end();
    bridge.kill();
  }
}
