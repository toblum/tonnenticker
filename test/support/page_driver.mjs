// Opens a page of the device in a narrow headless Chromium, with the simulator as the device.
// Needs playwright-core and its Chromium, see docs/entwicklung.md.

import assert from "node:assert/strict";
import { spawn } from "node:child_process";
import { createInterface } from "node:readline";
import { createRequire } from "node:module";
import path from "node:path";

const root = path.join(import.meta.dirname, "../..");
const { chromium } = createRequire(path.join(process.cwd(), "_"))(
  process.env.PLAYWRIGHT ?? "playwright-core",
);
const started = Date.now();

export const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms));

// The screen is at `port`, the page of the device at the next one. 0 takes any two.
export async function startSimulator(options, port = 0) {
  const simulator = spawn(path.join(root, ".pio/build/simulator/program"),
    ["--port", String(port), "--time", "2027-01-04T11:00", ...options],
    { cwd: root, stdio: ["ignore", "pipe", "inherit"] });
  const stopped = new Promise((resolve) => simulator.on("exit", resolve));
  const lines = createInterface({ input: simulator.stdout })[Symbol.asyncIterator]();
  const nextPort = async () => (await lines.next()).value.match(/localhost:(\d+)/)[1];
  const screen = `http://127.0.0.1:${await nextPort()}`;
  const page = await nextPort();
  await sleep(300);
  return {
    page,
    touch: async (x, y) => {
      await fetch(`${screen}/touch?x=${x}&y=${y}`, { method: "POST" });
      await fetch(`${screen}/release`, { method: "POST" });
    },
    // What can be read at the display
    texts: async () => (await (await fetch(`${screen}/texts`)).text()).split("\n"),
    // The light behind the display, 0 to 255
    backlight: async () => Number((await (await fetch(`${screen}/revision`)).text()).split(" ")[1]),
    picture: async () => Buffer.from(await (await fetch(`${screen}/screen.png`)).arrayBuffer()),
    // Out of the socket and in again
    powerCycle: () => fetch(`${screen}/power-cycle`, { method: "POST" }),
    stop: async () => {
      simulator.kill();
      await stopped;
    },
  };
}

// `prefix` is for the names of the pictures, `own` for the addresses the page may ask for.
export async function run(name, scenario, { prefix, own, device, url }) {
  const browser = await chromium.launch({
    channel: "chromium",
    // Every name leads to the device.
    args: [`--host-resolver-rules=MAP * 127.0.0.1:${device.page}`],
  });
  try {
    const page = await browser.newPage({ viewport: { width: 320, height: 568 }, deviceScaleFactor: 2, locale: "de-DE" });
    page.setDefaultTimeout(8000);
    const problems = [];
    page.on("pageerror", (error) => problems.push(String(error)));
    page.on("request", (request) => {
      if (!own.test(request.url())) problems.push(request.url());
    });
    await page.goto(url);
    const picture = async (view) => {
      // Wider than the phone or without a name for screen readers?
      problems.push(...await page.evaluate(() => {
        const found = [];
        if (document.documentElement.scrollWidth > innerWidth) found.push("wider than the screen");
        for (const element of document.querySelectorAll("button, input, select, summary")) {
          if (!element.checkVisibility()) continue;
          const box = element.getBoundingClientRect();
          if (!(element.labels?.[0]?.textContent || element.getAttribute("aria-label") || element.textContent)) found.push(`without a name: ${element.id}`);
          if (box.height < 40 && element.type !== "checkbox") found.push(`too small: ${element.id}`);
        }
        return found;
      }));
      await page.screenshot({ path: path.join(root, `.pio/screenshots/${prefix}-${name}-${view}.png`), fullPage: true });
      assert.deepEqual(problems, []);
    };
    await scenario(page, picture, device);
    assert.deepEqual(problems, []);
  } finally {
    await browser.close();
    await device.stop();
  }
  console.log(`${((Date.now() - started) / 1000).toFixed(1)} s  ${name}`);
}

// Runs them at the same time and ends the program.
export async function finish(...runs) {
  const results = await Promise.allSettled(runs);
  for (const { reason } of results) if (reason) console.error(reason);
  process.exit(results.some(({ reason }) => reason) ? 1 : 0);
}

export const heading = (page, text) => page.getByRole("heading", { name: text }).waitFor();

// Without a mouse or a finger, as with a screen reader.
export function keyboardOf(page) {
  const reach = async (label) => {
    for (let i = 0; i < 90; ++i) {
      const focused = await page.evaluate(() => {
        const element = document.activeElement;
        return element.getAttribute("aria-label") || element.labels?.[0]?.textContent || element.textContent;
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
  return { reach, press };
}
