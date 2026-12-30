#pragma once

namespace tonnenticker {

constexpr char kPage[] = R"html(<!doctype html>
<html lang="de">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width">
<title>Tonnenticker-Simulator</title>
<style>
  body { margin: 0; min-height: 100vh; display: grid; place-content: center; background: #333; }
  img { width: 640px; height: 480px; image-rendering: pixelated; cursor: pointer;
        touch-action: none; border-radius: 4px; }
  img.offline { opacity: 0.3; }
</style>
<img id="screen" alt="Bildschirm" draggable="false">
<script>
  const display = document.getElementById("screen");

  // One request after the other, so that a release never overtakes its touch.
  let queue = Promise.resolve();
  const post = (path) => {
    queue = queue.then(() => fetch(path, { method: "POST" })).catch(() => {});
  };
  const touch = (event) => {
    const box = display.getBoundingClientRect();
    const scale = (value, size, pixels) =>
      Math.min(pixels - 1, Math.max(0, Math.floor((value / size) * pixels)));
    const x = scale(event.clientX - box.left, box.width, 320);
    const y = scale(event.clientY - box.top, box.height, 240);
    post(`/touch?x=${x}&y=${y}`);
  };
  display.addEventListener("pointerdown", (event) => {
    display.setPointerCapture(event.pointerId);
    touch(event);
  });
  display.addEventListener("pointermove", (event) => {
    if (event.buttons) touch(event);
  });
  display.addEventListener("pointerup", () => post("/release"));
  display.addEventListener("pointercancel", () => post("/release"));

  let shown = "";
  const refresh = async () => {
    try {
      const revision = await (await fetch("/revision")).text();
      if (revision !== shown) {
        const image = await (await fetch("/screen.png")).blob();
        URL.revokeObjectURL(display.src);
        display.src = URL.createObjectURL(image);
        shown = revision;
      }
      display.className = "";
    } catch {
      display.className = "offline";
      shown = "";
    }
    setTimeout(refresh, 40);
  };
  refresh();
</script>
</html>
)html";

}  // namespace tonnenticker
