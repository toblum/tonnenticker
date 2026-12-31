#pragma once

namespace tonnenticker {

// Lets LVGL draw the images from scripts/generate_images.mjs. They are run-length encoded, which
// saves about 190 KB of firmware. LVGL's own decoder would unpack each image twice into memory
// that is scarce while an HTTPS connection is open; this one unpacks row by row.
// Call once after lv_init(). Packed images cannot be scaled or rotated.
void support_packed_images();

}  // namespace tonnenticker
