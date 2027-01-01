// Tests the settings page for the network at home with the simulator as the device, in a narrow
// headless Chromium.
//
//   pio run -e simulator && node test/settings_page_test.mjs [NAME...]    the names are at the end
//
// Needs playwright-core and its Chromium, see docs/entwicklung.md. Pictures:
// .pio/screenshots/settings-page-*.png

import assert from "node:assert/strict";
import { createHash } from "node:crypto";
import net from "node:net";
import { finish, heading, keyboardOf, run, sleep, startSimulator } from "./support/page_driver.mjs";

const home = "http://tonnenticker.local";

async function open(name, scenario, port, between = (device) => device) {
  if (process.argv.length > 2 && !process.argv.includes(name)) return;
  const device = await between(await startSimulator(["--language", "de"], port));
  await run(name, scenario,
    { prefix: "settings-page", device, own: /^http:\/\/tonnenticker\.local\//, url: home });
}

const pinIn = (texts) => texts.find((text) => /^\d{3} \d{3}$/.test(text));

async function newPin(device) {
  if (pinIn(await device.texts())) await device.touch(20, 20); // back
  await sleep(300);
  await device.touch(160, 60); // a free spot
  await sleep(300);
  const pin = pinIn(await device.texts());
  assert.ok(pin, "no PIN at the display");
  return pin;
}

async function logIn(page, device, names = ["PIN", "Anmelden", "Einstellungen"]) {
  await page.getByLabel(names[0], { exact: true }).fill(await newPin(device));
  await page.getByRole("button", { name: names[1] }).click();
  await page.locator("#settings").waitFor();
}

const saved = (page, form) => page.locator(`#${form}-done`).getByText(/^(Gespeichert|Saved)$/).waitFor();
const shows = async (device, text) => {
  for (let i = 0; i < 20; ++i, await sleep(100)) if ((await device.texts()).includes(text)) return;
  assert.fail(`not at the display: ${text}, but: ${await device.texts()}`);
};

async function keyboard(page, picture, device) {
  const { reach, press } = keyboardOf(page);
  await heading(page, "Einstellungen");
  await page.getByText("nicht verschlüsselt").waitFor();
  await picture("login");
  // Nothing about the household without the PIN
  assert.ok(!(await page.content()).includes("Bremen"));
  for (const path of ["/settings", "/state", "/countries", "/streets"]) {
    assert.equal(await page.evaluate(async (path) => (await fetch(path)).status, path), 401);
  }

  const pin = await newPin(device);
  await reach("PIN");
  await page.keyboard.type(pin === "111 111" ? "222222" : "111111");
  await page.keyboard.press("Enter");
  await page.getByText("Falsche PIN. Nächster Versuch in 2 Sekunden").waitFor();
  await picture("wrong-pin");
  await sleep(2100);
  await reach("PIN");
  await page.keyboard.press("Control+A");
  await page.keyboard.type(pin);
  await page.keyboard.press("Enter");
  await page.getByRole("heading", { name: "Adresse" }).waitFor();
  assert.equal(await page.evaluate(() => document.activeElement.tagName), "H1");
  assert.equal(await page.getByLabel("Straße").inputValue(), "Am Markt");
  assert.equal(pinIn(await device.texts()), undefined);
  await picture("settings");

  await reach("Helligkeit der LED");
  await page.keyboard.press("Home");
  await page.keyboard.press("ArrowRight");
  assert.equal(await page.locator("#percent").textContent(), "5 %");
  await page.keyboard.press("Enter");
  await saved(page, "reminder");

  await shows(device, "Papier");
  await reach("Papier");
  while (!await page.evaluate(() => document.activeElement.type === "checkbox")) await page.keyboard.press("Tab");
  await page.keyboard.press("Space");
  await press("Speichern");
  await saved(page, "bins");
  assert.ok(!(await device.texts()).includes("Papier"));
  await press("Weitere Abfallarten");
  assert.ok(await page.getByRole("checkbox", { name: "Schadstoffe" }).isVisible());
  await picture("all-bins");

  // The login lasts while this tab is open.
  await page.reload();
  await page.getByRole("heading", { name: "Adresse" }).waitFor();
  assert.equal(await page.locator("#percent").textContent(), "5 %");
  await press("Abmelden");
  await page.locator("#login").waitFor();
  assert.ok(!(await page.content()).includes("Papier"));
  await page.reload();
  await page.locator("#login").waitFor();
}

async function changes(page, picture, device) {
  await page.getByRole("button", { name: "English" }).click();
  await logIn(page, device, ["PIN", "Log in"]);
  await page.getByRole("button", { name: "Deutsch" }).waitFor();
  await page.waitForFunction(() => document.documentElement.lang === "de"); // as at the display
  await page.getByRole("button", { name: "English" }).click();
  await page.getByRole("heading", { name: "Address" }).waitFor();
  await shows(device, "Wednesday");

  // The device cannot store the language: said near the button, and by screen readers at once.
  const problem = page.getByRole("alert").filter({ hasText: "The memory of the device" });
  await page.route("**/settings", (route) => route.fulfill({ json: { problem: "The memory of the device does not work." } }));
  await page.getByRole("button", { name: "Deutsch" }).click();
  await problem.waitFor();
  const box = await problem.boundingBox();
  assert.ok(box.y > 0 && box.y < 120, "not near the button");
  assert.equal(await page.evaluate(() => document.documentElement.lang), "en");
  await picture("language-problem");
  await page.unroute("**/settings");
  await page.getByRole("button", { name: "English" }).click();
  await problem.waitFor({ state: "hidden" });

  const color = page.getByLabel("Paper: ", { exact: false });
  await color.fill("#aa00aa");
  await page.locator("#bins").getByRole("button", { name: "Save" }).click();
  await saved(page, "bins");
  await page.getByRole("button", { name: "Deutsch" }).click();
  await shows(device, "Mittwoch");
  assert.equal(await page.getByLabel("Papier: ").inputValue(), "#aa00aa");
  await page.getByRole("button", { name: "English" }).click();
  await shows(device, "Wednesday");

  const address = page.locator("#address");
  const street = page.getByLabel("Street");
  const check = address.getByRole("button", { name: "Check" });
  await street.fill("Fehler");
  await check.click();
  await address.getByText("Unknown address").waitFor();
  await address.getByText("What was saved before remains.").waitFor();
  await picture("unknown-address");
  await shows(device, "Wednesday");
  const anyway = page.getByRole("button", { name: "Save anyway" });
  assert.ok(await anyway.isHidden());
  await street.fill("Leer");
  await check.click();
  await anyway.waitFor();
  await street.fill("Leere Gasse");
  assert.ok(await anyway.isHidden());
  await street.fill("Leer");
  await anyway.waitFor();
  await picture("save-anyway");
  await anyway.click();
  await saved(page, "address");
  await street.fill("am m");
  await page.getByRole("button", { name: "Am Markt" }).click();
  await page.getByLabel("House number").fill("21");
  await check.click();
  await saved(page, "address");
  await shows(device, "Wednesday");

  const key = page.locator("#key");
  const input = key.getByLabel("API key");
  assert.equal(await input.getAttribute("type"), "password");
  await input.fill("wrong-example-key");
  await key.getByRole("button", { name: "Check" }).click();
  await key.getByText("Invalid API key").waitFor();
  await key.getByText("There is no key").waitFor();
  await picture("wrong-key");
  await input.fill("example-key");
  await key.getByRole("button", { name: "Check" }).click();
  await saved(page, "key");
  await key.getByText("There is a key").waitFor();
  assert.equal(await input.inputValue(), "");
  await page.reload();
  await key.getByText("There is a key").waitFor();
  assert.ok(!(await page.content()).includes("example-key"));
  await key.getByRole("button", { name: "Remove" }).click();
  await key.getByText("There is no key").waitFor();
}

// Brightness, night mode and rotation, only with the keyboard.
async function display(page, picture, device) {
  const { reach } = keyboardOf(page);
  const form = page.locator("#display");
  const lit = async (level) => {
    for (let i = 0; i < 30; ++i, await sleep(100)) if (await device.backlight() === level) return;
    assert.fail(`backlight ${await device.backlight()} instead of ${level}`);
  };
  const toggle = async (label) => {
    await reach(label);
    await page.keyboard.press("Space");
  };
  await logIn(page, device);
  await lit(255);
  assert.ok(await page.getByLabel("Helligkeit folgt dem Raumlicht").isChecked());
  assert.ok(!await page.getByLabel("Nachtmodus").isChecked());
  assert.ok(await page.getByLabel("Feste Helligkeit").isHidden());
  assert.ok(await page.getByLabel("Dunkel ab").isHidden());
  await picture("standard");

  await toggle("Helligkeit folgt dem Raumlicht");
  await reach("Feste Helligkeit");
  await page.keyboard.press("Home");
  assert.equal(await page.locator("#brightness-percent").textContent(), "10 %");
  await page.keyboard.press("ArrowRight");
  await page.keyboard.press("ArrowRight");
  const before = await device.picture();
  await toggle("Bild um 180° drehen");
  await page.keyboard.press("Enter");
  await saved(page, "display");
  await lit(51);
  await sleep(300);
  assert.ok(!before.equals(await device.picture()));

  // From 11:00 to 11:00 is no night, from 10:59 on it is.
  await toggle("Nachtmodus");
  assert.equal(await page.getByLabel("Dunkel ab").inputValue(), "22:00");
  assert.equal(await page.getByLabel("Wieder hell ab").inputValue(), "06:00");
  await page.getByLabel("Dunkel ab").fill("");
  let requests = 0;
  const count = () => ++requests;
  page.on("request", count);
  await page.keyboard.press("Enter");
  await sleep(300);
  assert.equal(requests, 0); // an empty time stops the form
  page.off("request", count);
  await page.getByLabel("Dunkel ab").fill("10:59");
  await page.getByLabel("Wieder hell ab").fill("12:30");
  await picture("all-of-it");
  await page.keyboard.press("Enter");
  await saved(page, "display");
  // The page knows what it has saved, without asking again.
  await page.getByLabel("Dunkel ab").fill("");
  await toggle("Nachtmodus");
  await page.keyboard.press("Enter");
  await page.waitForFunction(() => $("night_start").value === "10:59");
  await saved(page, "display");
  await toggle("Nachtmodus");
  await page.keyboard.press("Enter");
  await saved(page, "display");
  await page.reload();
  await form.waitFor();
  assert.ok(!await page.getByLabel("Helligkeit folgt dem Raumlicht").isChecked());
  assert.equal(await page.getByLabel("Feste Helligkeit").inputValue(), "20");
  assert.ok(await page.getByLabel("Bild um 180° drehen").isChecked());
  assert.equal(await page.getByLabel("Dunkel ab").inputValue(), "10:59");

  // An empty time does not matter without the night mode.
  await page.getByLabel("Dunkel ab").fill("");
  await toggle("Nachtmodus");
  await toggle("Bild um 180° drehen");
  await page.keyboard.press("Enter");
  await saved(page, "display");
  assert.equal(await page.evaluate(() => settings.night_start), "10:59");
  assert.equal(await page.locator("#night_start").inputValue(), "10:59");

  await page.getByRole("button", { name: "English" }).click();
  await page.getByLabel("Fixed brightness").waitFor();
  await page.getByLabel("Night mode").check();
  for (const box of await page.locator("#display input[type=checkbox]").all()) {
    assert.equal((await box.boundingBox()).width, 24); // also next to a long text
  }
  await picture("english");
}

// The address leads to some other server, or the device has started again.
async function elsewhere(page, picture, device) {
  await logIn(page, device);
  const lost = page.locator("#lost");
  const save = page.locator("#reminder").getByRole("button", { name: "Speichern" });
  let foreign = [];
  const leave = (answer) => page.route("**/*", (route) => {
    foreign.push(route.request());
    return route.fulfill(answer);
  });
  const nothingSent = async () => {
    for (const request of foreign) {
      assert.equal(`${request.method()} ${new URL(request.url()).pathname}`, "GET /hello");
      assert.equal((await request.allHeaders()).authorization, undefined);
    }
  };
  for (const answer of [
    { status: 200, body: "<p>Hello</p>", contentType: "text/html" },
    { status: 200, body: "{}", contentType: "application/json" },
    { status: 404, body: "" },
    { status: 302, headers: { location: `${home}/settings` } },
  ]) {
    foreign = [];
    await page.locator("#reminder_start").fill("13:00");
    await leave(answer);
    await save.click();
    await lost.waitFor();
    await page.locator("#reminder").getByText("Nicht gespeichert").waitFor();
    assert.ok(await save.isDisabled());
    await nothingSent();
    await page.unroute("**/*");
    await lost.waitFor({ state: "hidden" });
    assert.equal(await page.locator("#reminder_start").inputValue(), "13:00"); // typed, not sent
    assert.ok(await save.isEnabled());
  }
  await picture("again");

  // Something else that behaves like a device: the token is gone, and so is what has been typed.
  foreign = [];
  await leave({ status: 200, json: { session: "0".repeat(32) } });
  await save.click();
  await page.waitForFunction(() => !document.getElementById("settings"));
  await nothingSent().catch(() => foreign.forEach((request) => {
    assert.ok(["/hello", "/"].includes(new URL(request.url()).pathname));
  }));
  await page.unroute("**/*");
  await page.goto(home);
  await page.locator("#login").waitFor();

  // Logged in somewhere else in the meantime, so this login ends. What has been typed stays.
  await logIn(page, device);
  await page.locator("#reminder_start").fill("12:15");
  await page.evaluate(() => { token = ""; });
  await save.click();
  await page.locator("#login").waitFor();
  await logIn(page, device);
  assert.equal(await page.locator("#reminder_start").inputValue(), "12:15");
  await save.click();
  await saved(page, "reminder");
}

// Two at the same time. What one checks is not what the other wants to save.
async function twoBrowsers(page, picture, device) {
  await logIn(page, device);
  const other = await page.context().browser().newPage({ viewport: page.viewportSize(), locale: "de-DE" });
  other.setDefaultTimeout(8000);
  await other.goto(home);
  // Logged in, but then the contact is lost for a moment. The PIN is used up by now.
  await other.route("**/settings", (route) => route.abort(), { times: 1 });
  await logIn(other, device);
  const check = async (on, number) => {
    await on.getByLabel("Straße").fill("Leer");
    await on.getByLabel("Hausnummer").fill(number);
    await on.locator("#address").getByRole("button", { name: "Prüfen" }).click();
    await on.getByRole("button", { name: "Trotzdem speichern" }).waitFor();
  };
  await check(page, "1");
  await check(other, "2");
  await page.getByRole("button", { name: "Trotzdem speichern" }).click();
  await page.locator("#address").getByText("Inzwischen wurde etwas anderes geprüft").waitFor();
  assert.equal(await page.locator("#address-done").textContent(), "");
  await picture("outdated");
  assert.ok(await other.locator("#here li").count() > 0);
  await other.getByLabel("Papier: ").fill("#aa00aa");
  await other.getByRole("button", { name: "Trotzdem speichern" }).click();
  await saved(other, "address");
  // No dates there, so no bins of its own. What has not been saved yet stays.
  assert.equal(await other.locator("#here li").count(), 0);
  assert.equal(await other.locator('#others input[aria-label^="Papier: "]').inputValue(), "#aa00aa");

  // One address is refused, but before its page learns that, the other one removes the key.
  await page.route("**/state", async (route) => {
    await sleep(800); // the check has ended by now
    await other.evaluate(() => post("/remove-api-key", {}));
    await route.continue();
  }, { times: 1 });
  await page.getByLabel("Straße").fill("Fehler");
  await page.locator("#address").getByRole("button", { name: "Prüfen" }).click();
  await page.locator("#address").getByText("Inzwischen wurde etwas anderes geprüft").waitFor();
  assert.equal(await page.locator("#address-done").textContent(), "");
  await page.reload();
  await page.getByRole("heading", { name: "Adresse" }).waitFor();
  assert.equal(await page.getByLabel("Hausnummer").inputValue(), "2");
}

const port = 20000 + 2 * Math.floor(Math.random() * 10000);
async function restart(page, picture, device) {
  await logIn(page, device);
  await page.getByLabel("Straße").fill("Getippt");
  await device.stop();
  await page.locator("#bins").getByRole("button", { name: "Speichern" }).click();
  await page.locator("#lost").waitFor();
  await picture("no-contact");
  const next = await startSimulator(["--language", "de"], port);
  try {
    await page.locator("#login").waitFor({ timeout: 12000 });
    assert.equal(await page.locator("#street").inputValue(), "");
    await logIn(page, next);
    assert.equal(await page.getByLabel("Straße").inputValue(), "Am Markt");
  } finally {
    await next.stop();
  }
}

// As esptool builds it. The simulator checks it like the device.
function firmwareFile(version, project = "tonnenticker-2432S024C") {
  const description = Buffer.alloc(256);
  description.writeUInt32LE(0xabcd5432);
  description.write(version, 16);
  description.write(project, 48);
  const segment = Buffer.alloc(8);
  const code = Buffer.alloc(1_500_000, "code");
  const head = Buffer.alloc(24);
  head.set([0xe9, 2]);
  head[23] = 1;
  const parts = [head];
  let checksum = 0xef;
  for (const data of [description, code]) {
    segment.writeUInt32LE(data.length, 4);
    parts.push(Buffer.from(segment), data);
    for (const byte of data) checksum ^= byte;
  }
  const size = Buffer.concat(parts).length;
  parts.push(Buffer.alloc(15 - size % 16), Buffer.from([checksum]));
  const image = Buffer.concat(parts);
  return Buffer.concat([image, createHash("sha256").update(image).digest()]);
}

async function update(page, picture, device) {
  const form = page.locator("#update");
  const status = page.locator("#firmware");
  const send = async (name, buffer) => {
    await page.getByLabel("Firmware-Datei").setInputFiles({ name, buffer, mimeType: "application/octet-stream" });
    await form.getByRole("button", { name: "Installieren" }).click();
  };
  await page.locator("#login").getByText("Version unreleased").waitFor();
  assert.ok(await status.isHidden());
  await logIn(page, device);
  await form.getByText("Version unreleased").waitFor();
  const good = firmwareFile("1.4.0");
  await send("tonnenticker-1.4.0-flasher.zip", Buffer.concat([Buffer.from("PK\x03\x04"), good]));
  await form.getByText("keine Firmware-Datei").waitFor();
  await picture("wrong-file");
  await send("other.bin", firmwareFile("1.4.0", "arduino-lib-builder"));
  await form.getByText("anderes Gerät oder Projekt").waitFor();
  await send("large.bin", Buffer.alloc(3_000_000, 1));
  await form.getByText("zu groß").waitFor();
  await send("short.bin", good.subarray(0, 1_000_000));
  await form.getByText("beschädigt oder unvollständig").waitFor();
  await page.route("**/update?*", (route) => route.abort(), { times: 1 });
  await send("good.bin", good);
  await form.getByText("Übertragung ist abgebrochen").waitFor();
  assert.ok(await form.getByRole("button", { name: "Installieren" }).isEnabled());

  await page.locator("#reminder_start").fill("16:00");
  await page.locator("#reminder").getByRole("button").click();
  await saved(page, "reminder");
  await send("tonnenticker-1.4.0.bin", good);
  await form.getByText("Bitte nicht ausstecken").waitFor();
  await picture("sending");
  await form.getByText("Neustart").waitFor();
  assert.ok(await page.locator("#lost").isHidden());
  await shows(device, "Neustart");
  // The page comes back by itself, together with the device.
  await page.locator("#login").getByText("Version 1.4.0").waitFor({ timeout: 20000 });
  await status.getByText("prüft diese Version noch").waitFor();
  await picture("trial");
  await logIn(page, device);
  assert.equal(await page.locator("#reminder_start").inputValue(), "16:00");
  await status.getByText("Version 1.4.0. Das Update ist fertig.").waitFor({ timeout: 40000 });
  await picture("done");
  await page.getByRole("button", { name: "English" }).click();
  await status.getByText("The update is done.").waitFor();
  await page.reload();
  await page.locator("#settings").waitFor();
  assert.ok(await status.isHidden());

  // This one is cut off from the power before it has proven itself.
  await page.getByRole("button", { name: "Deutsch" }).click();
  await send("tonnenticker-1.5.0.bin", firmwareFile("1.5.0"));
  await page.locator("#login").getByText("Version 1.5.0").waitFor({ timeout: 20000 });
  await device.powerCycle();
  await status.getByText("Version 1.4.0. Die neue Firmware ist nicht richtig gestartet.").waitFor();
  await picture("returned");
}

// Between browser and device, so that something can get lost: with `drop` the answers to uploads, with
// `swallow` the uploads themselves.
// Browsers send one again by themselves if its connection has been in use before.
async function withLosses(device) {
  const between = { ...device, drop: false, swallow: false };
  const server = net.createServer((browser) => {
    const onward = net.connect(device.page, "127.0.0.1");
    let lose = false, swallow = false;
    browser.on("data", (data) => {
      if (between.swallow && data.includes("POST /update")) swallow = true;
      if (swallow) return;
      if (between.drop && data.includes("POST /update")) lose = true;
      onward.write(data);
    });
    onward.on("data", (data) => (lose ? browser.destroy() : browser.write(data)));
    for (const [one, other] of [[browser, onward], [onward, browser]]) {
      one.on("error", () => {});
      one.on("close", () => other.destroy());
    }
  });
  await new Promise((resolve) => server.listen(0, "127.0.0.1", resolve));
  between.page = server.address().port;
  return between;
}

async function unclear(page, picture, device) {
  const form = page.locator("#update");
  const status = page.locator("#firmware");
  const send = async (buffer) => {
    await page.getByLabel("Firmware-Datei").setInputFiles({ name: "new.bin", buffer, mimeType: "application/octet-stream" });
    await form.getByRole("button", { name: "Installieren" }).click();
  };
  const good = firmwareFile("1.6.0");
  await logIn(page, device);

  // The device has refused the file, but nobody hears it.
  device.drop = true;
  await send(good.subarray(0, 1_000_000));
  await form.getByText("Die bisherige Firmware läuft weiter.").waitFor();
  assert.ok(await status.isHidden());

  // It has accepted the file, and nobody hears that either.
  await send(good);
  await form.getByText("noch nicht bekannt").waitFor();
  await picture("unclear");
  device.drop = false;
  await page.locator("#login").getByText("Version 1.6.0").waitFor({ timeout: 20000 });
  await status.getByText("prüft diese Version noch").waitFor();
  await logIn(page, device);
  await status.getByText("Version 1.6.0. Das Update ist fertig.").waitFor({ timeout: 40000 });

  // The same version once more. Before the restart a new page must not take the old one for it.
  await send(good);
  await form.getByText("Neustart").waitFor();
  await page.reload();
  await status.getByText("noch nicht bekannt").waitFor();
  await picture("reloaded");
  await page.locator("#login").waitFor({ timeout: 20000 });
  await status.getByText("prüft diese Version noch").waitFor();
  await device.powerCycle();
  await status.getByText("Version 1.6.0. Die neue Firmware ist nicht richtig gestartet.").waitFor({ timeout: 20000 });

  // The power fails before the device has the whole file, although the browser has sent it all. The
  // version before and after is the same, so that proves nothing.
  await logIn(page, device);
  device.swallow = true;
  await send(good);
  await form.getByText("Wird geprüft").waitFor();
  await device.powerCycle();
  await status.getByText("ist nicht bekannt, weil die Version dieselbe ist").waitFor({ timeout: 20000 });
  await picture("same-version");
  device.swallow = false;

  await logIn(page, device);
  const problem = "Die Anmeldung ist zu Ende.";
  await page.route("**/update?*", (route) => route.fulfill({ json: { problem, logged_out: true } }), { times: 1 });
  await send(good);
  await page.locator("#login").getByText(problem).waitFor();
}

await finish(open("update", update), open("unclear", unclear, 0, withLosses), open("de", keyboard), open("en", changes), open("elsewhere", elsewhere),
  open("two", twoBrowsers), open("display", display), open("restart", restart, port));
