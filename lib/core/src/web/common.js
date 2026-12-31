"use strict";
// What both pages have in common. Each defines `identity`, read(), startOver() and formChanged().
const $ = (id) => document.getElementById(id);
const fields = ["country", "zone", "zip", "city", "street", "house_number"];
let texts = {}, countries = [];
let session = ""; // of the device, see recognise()
let token = ""; // from the login, only on the page at home
let view = "", missed = 0, lost = false;

// `pass` is the token, only for a device that has just been recognised.
async function request(path, data, patience = 6000, pass = "") {
  const stop = new AbortController();
  const alarm = setTimeout(() => stop.abort(), patience);
  try {
    const response = await fetch(path, {
      signal: stop.signal,
      cache: "no-store",
      redirect: "error",
      headers: { ...(pass && { Authorization: `Bearer ${pass}` }), ...(data && { "Content-Type": "application/json" }) },
      ...(data && { method: "POST", body: JSON.stringify(data) }),
    });
    if (data && response.status === 400) return { problem: texts.invalid_entry };
    if (response.status !== 200 || !/^application\/json\b/.test(response.headers.get("Content-Type"))) {
      throw Object.assign(new Error("no answer of the device"), { status: response.status });
    }
    return await response.json();
  } finally {
    clearTimeout(alarm);
  }
}

function setLost(now) {
  if (lost !== now) for (const button of document.querySelectorAll("button.main")) button.disabled = now;
  lost = now;
  $("lost").hidden = !lost || view === "finished";
}

// Asks the device who it is. Only this counts as contact: in another network or without the hotspot
// the address belongs to somebody else. Nobody there knows the session.
async function recognise(patience) {
  let next;
  try {
    next = await request(identity, undefined, patience);
    if (!/^[0-9a-f]{32}$/.test(next?.session)) throw new Error("another server");
  } catch (error) {
    // The radio of the device may be on another channel for a moment.
    if (++missed > 1) setLost(true);
    throw error;
  }
  missed = 0;
  setLost(false);
  if (session && next.session !== session) startOver();
  session = next.session;
  return next;
}

// Sends something once, and only to the device this page has come from. Never tries again: until
// then the phone may be elsewhere.
async function post(path, data, mine = session) {
  if (lost) throw new Error("no contact");
  try {
    await recognise(2500);
  } catch (error) {
    setLost(true);
    error.unsent = true;
    throw error;
  }
  if (session !== mine) throw new Error("the device has started again");
  return request(path, data, 6000, token);
}

const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms));

function option(value, text) {
  const element = document.createElement("option");
  element.value = value;
  element.textContent = text;
  return element;
}

function choices(list, names, choose) {
  list.replaceChildren(...names.map((name) => {
    const button = document.createElement("button");
    button.type = "button";
    button.textContent = name;
    button.onclick = () => choose(name);
    const item = document.createElement("li");
    item.append(button);
    return item;
  }));
  list.hidden = !names.length;
}

async function translateTo(chosen, path) {
  texts = await request(path);
  document.documentElement.lang = chosen;
  document.querySelectorAll("[data-t]").forEach((element) => (element.textContent = texts[element.dataset.t]));
  for (const code of ["de", "en"]) $(code).setAttribute("aria-pressed", code === chosen);
  for (const id of ["places", "streets"]) $(id).setAttribute("aria-label", texts.suggestions);
}

async function loadCountries() {
  const chosen = $("country").value;
  countries = await read("/countries");
  $("country").replaceChildren(...countries.map(({ code, name }) => option(code, name)));
  if (chosen) $("country").value = chosen;
}

// --- Address ---

function fillAddress(address) {
  for (const id of fields.slice(2)) $(id).value = address[id];
  $("country").value = address.country;
  showZones(address.zone);
}

const country = () => countries.find(({ code }) => code === $("country").value);

function showZones(chosen) {
  const zones = country().zones || [];
  $("zone-field").hidden = !zones.length;
  $("zone").replaceChildren(option("", "…"), ...zones.map((name) => option(name, name)));
  $("zone").value = zones.includes(chosen) ? chosen : "";
}

const entries = () => Object.fromEntries(fields.map((id) => [id, $(id).value]));

const form = () => JSON.stringify(entries());

// Suggestions after a pause in typing. Whatever goes wrong here, everything can be typed.
function suggester(path, show) {
  let wait = 0, latest = 0;
  const forget = () => {
    clearTimeout(wait);
    return ++latest;
  };
  const look = () => {
    const mine = forget(), device = session;
    if (!country().lookup) return show({ names: [] });
    wait = setTimeout(async () => {
      try {
        const { country, zip, city, street } = entries();
        for (let tries = 5; tries; --tries) {
          let answer = await post(path, { country, zip, city, street }, device);
          const { query } = answer;
          while (mine === latest && answer.query === query) {
            show(answer);
            if (!answer.searching) return;
            await sleep(500);
            answer = await read(path);
          }
          // Another phone has asked for something else. It gets its answer first, or both would
          // disturb each other forever.
          while (mine === latest && answer.searching) {
            await sleep(500);
            answer = await read(path);
          }
          await sleep(700 + 1000 * Math.random());
          if (mine !== latest) return;
        }
        show({ failed: true });
      } catch {}
    }, 300);
  };
  return Object.assign(look, { forget });
}

let foundPlace = "";
const lookForPlaces = suggester("/places", ({ names = [], searching }) => {
  if (searching) return;
  // Only replaces what came from here.
  if (names.length === 1 && ["", foundPlace].includes($("city").value) && $("city").value !== names[0]) {
    $("city").value = foundPlace = names[0];
    newLocation();
  }
  choices($("places"), names.length > 1 ? names : [], (name) => {
    $("city").value = foundPlace = name;
    $("places").hidden = true;
    newLocation();
    $("street").focus();
    formChanged();
  });
});
const lookForStreets = suggester("/streets", ({ names = [], searching, failed }) => {
  $("street-status").textContent = !country().lookup || !$("street").value ? ""
    : searching ? texts.searching_streets
    : failed ? texts.street_lookup_failed
    : $("street").value.length > 2 && !names.length ? texts.no_streets : "";
  if (names.length === 1 && names[0] === $("street").value) names = [];
  choices($("streets"), names, (name) => {
    $("street").value = name;
    $("streets").hidden = true;
    $("house_number").focus();
    formChanged();
  });
});

// The streets found so far belong to another town.
function newLocation() {
  lookForStreets.forget();
  choices($("streets"), []);
  $("street-status").textContent = "";
  if ($("street").value) lookForStreets();
}

$("country").onchange = () => {
  for (const id of fields.slice(2)) $(id).value = "";
  showZones("");
  lookForPlaces();
  newLocation();
};
$("zip").oninput = () => {
  lookForPlaces();
  newLocation();
};
$("city").oninput = newLocation;
$("street").oninput = lookForStreets;
$("address").oninput = () => formChanged();
