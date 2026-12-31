// Opens the setup page for phones in a narrow headless Chromium, with the simulator as the device.
//
//   pio run -e simulator && node test/phone_page_test.mjs
//
// Needs playwright-core and its Chromium, see docs/entwicklung.md. The browser believes that every
// name leads to the simulator, as in the hotspot. Pictures: .pio/screenshots/page-*.png

import assert from "node:assert/strict";
import { spawn } from "node:child_process";
import { createInterface } from "node:readline";
import { createRequire } from "node:module";
import path from "node:path";

const root = path.join(import.meta.dirname, "..");
const { chromium } = createRequire(path.join(process.cwd(), "_"))(
  process.env.PLAYWRIGHT ?? "playwright-core",
);
const started = Date.now();
const done = (what) => console.log(`${((Date.now() - started) / 1000).toFixed(1)} s  ${what}`);

async function startSimulator() {
  const process = spawn(path.join(root, ".pio/build/simulator/program"),
    ["--port", "0", "--time", "2027-01-04T11:00", "--language", "de", "--response", ""],
    { cwd: root, stdio: ["ignore", "pipe", "inherit"] });
  const lines = createInterface({ input: process.stdout })[Symbol.asyncIterator]();
  const port = async () => (await lines.next()).value.match(/localhost:(\d+)/)[1];
  const screen = `http://127.0.0.1:${await port()}`;
  const phone = await port();
  const touch = async (x, y) => {
    await fetch(`${screen}/touch?x=${x}&y=${y}`, { method: "POST" });
    await fetch(`${screen}/release`, { method: "POST" });
  };
  await new Promise((resolve) => setTimeout(resolve, 300));
  await touch(160, 70); // Per Handy einrichten
  await new Promise((resolve) => setTimeout(resolve, 300));
  return { phone, touch, stop: () => process.kill() };
}

async function run(name, scenario) {
  const device = await startSimulator();
  const browser = await chromium.launch({
    channel: "chromium",
    args: [`--host-resolver-rules=MAP * 127.0.0.1:${device.phone}`],
  });
  try {
    const page = await browser.newPage({ viewport: { width: 320, height: 568 }, deviceScaleFactor: 2 });
    page.setDefaultTimeout(8000);
    const problems = [];
    page.on("pageerror", (error) => problems.push(String(error)));
    page.on("request", (request) => {
      if (!/^http:\/\/(4\.3\.2\.1|captive\.apple\.com)\//.test(request.url())) problems.push(request.url());
    });
    await page.goto("http://captive.apple.com/hotspot-detect.html");
    assert.equal(page.url(), "http://4.3.2.1/");
    const picture = async (view) => {
      // Wider than the phone or without a name for screen readers?
      problems.push(...await page.evaluate(() => {
        const found = [];
        if (document.documentElement.scrollWidth > innerWidth) found.push("wider than the screen");
        for (const element of document.querySelectorAll("button, input, select")) {
          if (!element.checkVisibility()) continue;
          const box = element.getBoundingClientRect();
          if (!(element.labels?.[0]?.textContent || element.getAttribute("aria-label") || element.textContent)) found.push(`without a name: ${element.id}`);
          if (box.height < 40 && element.type !== "checkbox") found.push(`too small: ${element.id}`);
        }
        return found;
      }));
      await page.screenshot({ path: path.join(root, `.pio/screenshots/page-${name}-${view}.png`), fullPage: true });
      assert.deepEqual(problems, []);
    };
    await scenario(page, picture, device);
    assert.deepEqual(problems, []);
  } finally {
    await browser.close();
    device.stop();
  }
  done(name);
}

const heading = (page, text) => page.getByRole("heading", { name: text }).waitFor();

// Without a mouse or a finger, as with a screen reader.
async function keyboard(page, picture) {
  const reach = async (label) => {
    for (let i = 0; i < 40; ++i) {
      const focused = await page.evaluate(() => {
        const element = document.activeElement;
        return element.labels?.[0]?.textContent || element.textContent;
      });
      if (focused.startsWith(label)) return;
      await page.keyboard.press("Tab");
    }
    assert.fail(`Not to be reached with the keyboard: ${label}`);
  };
  const press = async (label) => {
    await reach(label);
    await page.keyboard.press("Enter");
  };
  await heading(page, "Schritt 1 von 2: WLAN");
  await page.getByRole("button", { name: "Beispielnetz" }).waitFor();
  await picture("networks");
  await press("Beispielnetz");
  await heading(page, "Beispielnetz");
  assert.equal(await page.evaluate(() => document.activeElement.id), "login-title");
  await reach("Passwort");
  await page.keyboard.type("falsches-test");
  await picture("password");
  await page.keyboard.press("Enter");
  await heading(page, "Verbinde …");
  await picture("connecting");
  await page.getByText("Falsches Passwort").waitFor();
  await picture("wrong-password");
  await reach("Passwort anzeigen");
  await page.keyboard.press("Space");
  assert.equal(await page.locator("#password").inputValue(), "falsches-test");
  assert.equal(await page.locator("#password").getAttribute("type"), "text");
  await page.keyboard.press("Shift+Tab");
  await page.keyboard.press("Control+A");
  await page.keyboard.type("test1234");
  await page.keyboard.press("Enter");

  await heading(page, "Schritt 2 von 2: Adresse");
  assert.ok(await page.getByText("Falsches Passwort").isHidden());
  await reach("Postleitzahl");
  await page.keyboard.type("28195");
  await page.waitForFunction(() => document.getElementById("city").value === "Bremen");
  await reach("Straße");
  await page.keyboard.type("am m");
  await page.getByRole("button", { name: "Am Markt" }).waitFor();
  await picture("streets");
  await press("Am Markt");
  await reach("Hausnummer");
  await page.keyboard.type("21");
  await picture("address");
  await page.keyboard.press("Enter");
  await heading(page, "Suche Termine …");
  await picture("checking");
  await heading(page, "Fertig!");
  await picture("finished");
  // The hotspot is off by now, which is nothing to worry about.
  await page.waitForTimeout(4500);
  assert.ok(await page.getByText("Kein Kontakt").isHidden());
}

async function failures(page, picture, device) {
  await page.getByRole("button", { name: "English" }).click();
  await heading(page, "Step 1 of 2: Wi-Fi");
  assert.equal(await page.evaluate(() => document.documentElement.lang), "en");
  await picture("networks");
  await page.getByRole("button", { name: "Enter another network" }).click();
  await page.getByRole("button", { name: "Connect" }).click();
  await page.getByText("Please enter the name").waitFor();
  await page.getByLabel("Name of the network").fill("Verstecktes Netz");
  await page.getByLabel("Password", { exact: true }).fill("short");
  await page.getByRole("button", { name: "Connect" }).click();
  await page.getByText("At least 8 characters").waitFor();
  await picture("hidden-network");
  await page.getByRole("button", { name: "Back" }).click();
  await page.getByRole("button", { name: "Kaputter Router" }).click();
  await page.getByLabel("Password", { exact: true }).fill("test1234");
  await page.getByRole("button", { name: "Connect" }).click();
  await page.getByText("No connection").waitFor();
  await page.getByRole("button", { name: "Back" }).click();
  await page.getByText("No connection").waitFor({ state: "hidden" });

  // The radio changes its channel and the phone loses the hotspot for a while.
  await page.getByRole("button", { name: "Café Offen" }).click();
  await heading(page, "Connecting …");
  await page.route("**/*", (route) => route.abort());
  await page.getByText("No contact with the device").waitFor();
  await picture("no-contact");
  await page.unroute("**/*");
  await heading(page, "Step 2 of 2: Address");
  assert.ok(await page.getByText("No contact with the device").isHidden());

  await page.getByLabel("Country").selectOption("United States");
  await page.getByLabel("Postal code").fill("96813");
  await page.getByLabel("Town or city").fill("Honolulu");
  await page.getByLabel("Street").fill("Test");
  await page.getByRole("button", { name: "Check" }).click();
  await page.locator("#address-problem", { hasText: "Which local time?" }).waitFor();
  await picture("time-zone");
  await page.getByLabel("Country").selectOption("Germany");
  await page.getByLabel("Postal code").fill("28195");
  await page.waitForFunction(() => document.getElementById("city").value === "Bremen");
  await page.getByLabel("Street").fill("Fehler");
  await page.getByRole("button", { name: "Check" }).click();
  await page.getByText("Unknown address").waitFor();
  await picture("unknown-address");

  // Whoever opens the page again can go on.
  await page.reload();
  await page.getByText("Unknown address").waitFor();
  assert.equal(await page.getByLabel("Street").inputValue(), "Fehler");
  await page.getByRole("button", { name: "Change Wi-Fi" }).click();
  await page.getByRole("button", { name: "Keep this Wi-Fi: Café Offen" }).click();
  await heading(page, "Step 2 of 2: Address");

  await device.touch(240, 200); // Continue here
  await page.getByText("No contact with the device").waitFor({ timeout: 15000 });
}

const results = await Promise.allSettled([run("de", keyboard), run("en", failures)]);
for (const { reason } of results) if (reason) console.error(reason);
process.exit(results.some(({ reason }) => reason) ? 1 : 0);
