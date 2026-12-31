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
  await page.locator("#failure").getByText("Fehler, 28195 Bremen").waitFor();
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

// The phone has left the hotspot, but the address leads to some other server.
async function elsewhere(page, picture, device) {
  let foreign = [];
  const leave = async (answer) => {
    foreign = [];
    await page.route("**/*", (route) => {
      foreign.push(`${route.request().method()} ${new URL(route.request().url()).pathname}`);
      return route.fulfill(answer);
    });
  };
  const nothingSent = () => assert.deepEqual(foreign.filter((request) => request !== "GET /state"), []);
  const password = page.getByLabel("Passwort", { exact: true });
  const lost = page.getByText("Kein Kontakt zum Gerät");
  const answers = [
    { status: 200, body: "<p>Hello</p>", contentType: "text/html" },
    { status: 200, body: "{}", contentType: "application/json" },
    { status: 200, body: "null", contentType: "application/json" },
    { status: 200, body: '{"session":', contentType: "application/json" },
    { status: 400, body: "{}", contentType: "application/json" },
    { status: 404, body: "" },
    { status: 302, headers: { location: "http://4.3.2.1/countries" } },
    // Whatever repeats the session without being the device: a proxy with a page around it, an error
    "session as html", "session with 400", "session with 500",
    { status: 200, body: JSON.stringify({ session: "0".repeat(32), step: "wifi" }), contentType: "application/json" },
  ];
  for (let answer of answers) {
    if (typeof answer === "string") {
      const body = await page.evaluate(async () => (await fetch("/state")).text());
      answer = answer.endsWith("html") ? { status: 200, body, contentType: "text/html" }
        : { status: Number(answer.slice(-3)), body, contentType: "application/json" };
    }
    await page.getByRole("button", { name: "Beispielnetz" }).click();
    await password.fill("test1234");
    await leave(answer);
    await page.getByRole("button", { name: "Verbinden" }).click();
    if (answer === answers.at(-1)) {
      // A server that behaves like another device gets to see nothing, and nothing remains.
      await page.waitForFunction(() => document.getElementById("password").value === "");
      nothingSent();
      break;
    }
    await lost.waitFor();
    assert.ok(await page.getByRole("button", { name: "Verbinden" }).isDisabled());
    await password.press("Enter");
    await page.waitForTimeout(1200);
    assert.equal(await password.inputValue(), "test1234");
    nothingSent();
    await page.unroute("**/*");
    await lost.waitFor({ state: "hidden" });
    // Sent only when somebody asks for it again
    await page.waitForTimeout(500);
    assert.equal(await password.inputValue(), "test1234");
    assert.ok(await page.getByRole("button", { name: "Verbinden" }).isEnabled());
    await page.getByRole("button", { name: "Zurück" }).click();
  }
  await page.unroute("**/*");
  await heading(page, "Schritt 1 von 2: WLAN");
  await page.getByRole("button", { name: "Beispielnetz" }).click();
  await password.fill("test1234");
  await page.getByRole("button", { name: "Verbinden" }).click();
  await heading(page, "Schritt 2 von 2: Adresse");
  await page.getByLabel("Postleitzahl").fill("28195");
  await page.waitForFunction(() => document.getElementById("city").value === "Bremen");
  await leave(answers[0]);
  await page.getByLabel("Straße").fill("am");
  await lost.waitFor();
  await page.getByLabel("Straße").fill("am m");
  await page.waitForTimeout(1000);
  nothingSent();
  await page.unroute("**/*");
  await lost.waitFor({ state: "hidden" });
  assert.equal(await page.getByLabel("Straße").inputValue(), "am m");

  // A search that has to wait for another phone belongs to its town and to its hotspot.
  const asked = [];
  const displaced = () => page.route("**/streets", (route) => {
    const mine = route.request().method() === "POST";
    if (mine) asked.push(route.request().postDataJSON());
    return route.fulfill({ json: { query: mine ? "mine" : "of another phone", searching: mine, names: [] } });
  });
  const street = page.getByLabel("Straße");
  await displaced();
  const isDisplaced = () => page.waitForResponse((response) =>
    response.url().endsWith("/streets") && response.request().method() === "GET");
  let search = isDisplaced();
  await street.fill("am ma");
  await search;
  await page.getByLabel("Postleitzahl").fill("21465");
  asked.length = 0;
  await page.waitForTimeout(2500);
  assert.ok(asked.length > 0);
  assert.deepEqual(asked.filter(({ zip }) => zip !== "21465"), []);
  search = isDisplaced();
  await street.fill("am m");
  await search;
  await leave(answers.at(-1));
  await page.evaluate(() => follow()); // notices the other server before the search goes on
  assert.equal(await page.locator("#street").inputValue(), "");
  await page.waitForTimeout(2500);
  assert.deepEqual(foreign.filter((request) => !request.startsWith("GET ")), []);
  await page.unroute("**/*");
  await page.unroute("**/streets");
  await heading(page, "Schritt 2 von 2: Adresse");
  await page.getByLabel("Postleitzahl").fill("28195");
  await street.fill("am m");
  await page.getByRole("button", { name: "Am Markt" }).waitFor();
  await page.getByLabel("Postleitzahl").fill("2819");
  await page.getByRole("button", { name: "Am Markt" }).waitFor({ state: "hidden" });

  // The hotspot is opened again, so everything typed for the earlier one goes.
  await device.touch(240, 200); // Am Display weiter
  await lost.waitFor();
  await device.touch(30, 20); // back to the networks
  await new Promise((resolve) => setTimeout(resolve, 2200));
  await device.touch(160, 70);
  await lost.waitFor({ state: "hidden" });
  assert.equal(await page.locator("#street").inputValue(), "");
  await heading(page, "Schritt 1 von 2: WLAN");
}

async function twoPhones(page, picture) {
  const other = await page.context().browser().newPage({ viewport: page.viewportSize() });
  other.setDefaultTimeout(8000);
  await other.goto("http://4.3.2.1/");
  const password = page.getByLabel("Passwort", { exact: true });
  const connect = async (on, name, text) => {
    await on.getByRole("button", { name }).click();
    await on.getByLabel("Passwort", { exact: true }).fill(text);
    await on.getByRole("button", { name: "Verbinden" }).click();
  };
  await page.getByRole("button", { name: "Beispielnetz" }).click();
  await password.fill("test-first");
  await connect(other, "Kaputter Router", "test1234");
  await page.getByText("Keine Verbindung").waitFor();
  await heading(page, "Schritt 1 von 2: WLAN"); // has to choose again
  assert.equal(await page.locator("#password").inputValue(), "");
  await picture("other-phone");
  // An older failure does not take away what is being typed.
  await page.getByRole("button", { name: "Beispielnetz" }).click();
  await password.fill("test1234");
  await page.waitForTimeout(3500);
  assert.equal(await password.inputValue(), "test1234");
  await page.getByRole("button", { name: "Verbinden" }).click();
  await heading(page, "Schritt 2 von 2: Adresse");
  await heading(other, "Schritt 2 von 2: Adresse");

  // Both look for a town at the same time, and each gets its own.
  for (let round = 0; round < 3; ++round) {
    await Promise.all([[page, "28195"], [other, "21465"]].map(async ([on, zip]) => {
      await on.getByLabel("Ort", { exact: true }).fill("");
      await on.getByLabel("Postleitzahl").fill("");
      await on.getByLabel("Postleitzahl").pressSequentially(zip);
    }));
    const town = (on, name) => on.waitForFunction((name) => {
      const { value } = document.getElementById("city");
      if (value && value !== name) throw new Error(`the town of the other phone: ${value}`);
      return value === name;
    }, name);
    await Promise.all([town(page, "Bremen"), town(other, "Reinbek")]);
  }

  const check = async (on, number) => {
    await on.getByLabel("Postleitzahl").fill("28195");
    await on.waitForFunction(() => document.getElementById("city").value === "Bremen");
    await on.getByLabel("Straße").fill("Leer");
    await on.getByLabel("Hausnummer").fill(number);
    await on.getByRole("button", { name: "Prüfen" }).click();
    await on.getByText(`Leer ${number}, 28195 Bremen`).first().waitFor();
    await heading(on, "Schritt 2 von 2: Adresse");
  };
  const save = page.getByRole("button", { name: "Trotzdem speichern" });
  await check(page, "1");
  await save.waitFor();
  await picture("save-anyway");
  await page.getByLabel("Hausnummer").fill("2");
  await save.waitFor({ state: "hidden" });
  await page.getByLabel("Hausnummer").fill("1");
  await save.waitFor();
  await check(other, "3");
  await save.waitFor({ state: "hidden" });
  await page.getByText("Leer 3, 28195 Bremen").waitFor(); // whose failure this is
  assert.equal(await page.getByLabel("Hausnummer").inputValue(), "1");
  await other.getByRole("button", { name: "Trotzdem speichern" }).click();
  await heading(page, "Fertig!");
}

const results = await Promise.allSettled([
  run("de", keyboard), run("en", failures), run("elsewhere", elsewhere), run("two", twoPhones)]);
for (const { reason } of results) if (reason) console.error(reason);
process.exit(results.some(({ reason }) => reason) ? 1 : 0);
