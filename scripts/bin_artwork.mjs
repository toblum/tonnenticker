// The bin illustrations, drawn for this project as SVG fragments.
//
// Shapes consist of three layers. "body" is tinted with the colour of the bin, "shade"
// is drawn in black and "light" in white on top of it, so any bin colour works.
// Emblems have one layer and are also used on their own.

const bodyOf = (d) => `<path d="${d}"/>`;
const wheel = (x, y, r) => `<circle cx="${x}" cy="${y}" r="${r}"/>`;

// 72 x 72, standing on the bottom edge. The emblem is centred at `emblem`.
export const shapes = {
  wheelie: {
    emblem: [36, 42],
    body: bodyOf(
      "M22 3H50Q53 3 53 6V9H57Q62 9 62.5 14L63 18Q63 20 61 20H59.5L55.6 63Q55.2 67 51 67H21Q16.8 67 16.4 63L12.5 20H11Q9 20 9 18L9.5 14Q10 9 15 9H19V6Q19 3 22 3Z",
    ),
    shade:
      `<path fill-opacity=".35" d="M23.5 6H48.5V9H23.5Z"/>` +
      `<path fill-opacity=".3" d="M12.5 20H59.5L59 25H13Z"/>` +
      `<path fill-opacity=".14" d="M52 25H59L55.6 63Q55.2 67 51 67H46Z"/>` +
      `<path fill-opacity=".85" d="M16 60H22Q27 60 27 65V71H17Q14 71 14 67V62Q14 60 16 60ZM56 60H50Q45 60 45 65V71H55Q58 71 58 67V62Q58 60 56 60Z"/>`,
    light:
      `<path fill-opacity=".38" d="M15 11.5H57Q60 11.5 60.3 14.5H11.7Q12 11.5 15 11.5Z"/>` +
      `<path fill-opacity=".22" d="M16 27H20L23 58H18.8Z"/>`,
  },
  container: {
    emblem: [36, 45],
    body: bodyOf(
      "M4 24Q4 9 19 9H53Q68 9 68 24V27Q68 28 67 28H66.5L70 30V36L66 35L62.5 61Q62 64 59 64H13Q10 64 9.5 61L6 35L2 36V30L5.5 28H5Q4 28 4 27Z",
    ),
    shade:
      `<path fill-opacity=".3" d="M5.2 28H66.8L66.3 32.5H5.7Z"/>` +
      `<path fill-opacity=".14" d="M58 32.5H66.3L62.5 61Q62 64 59 64H53Z"/>` +
      `<path fill-opacity=".25" d="M30 19H42V22H30Z"/>` +
      `<path fill-opacity=".85" d="M12 61H22V64H12ZM50 61H60V64H50Z"/><g fill-opacity=".85">${wheel(17, 66.5, 5)}${wheel(55, 66.5, 5)}</g>`,
    light:
      `<path fill-opacity=".38" d="M19 12H53Q60 12 63 17H9Q12 12 19 12Z"/>` +
      `<path fill-opacity=".22" d="M9.5 35H13.5L16.5 58H12.6Z"/>` +
      `<g fill-opacity=".5">${wheel(17, 66.5, 1.8)}${wheel(55, 66.5, 1.8)}</g>`,
  },
  igloo: {
    emblem: [36, 47],
    body: bodyOf(
      "M31 7Q31 2 36 2T41 7V8Q62 11 62 38V62Q62 66 58 66H57V71H48V66H24V71H15V66H14Q10 66 10 62V38Q10 11 31 8Z",
    ),
    shade:
      `<circle cx="24" cy="24" r="6.5" fill-opacity=".7"/><circle cx="48" cy="24" r="6.5" fill-opacity=".7"/>` +
      `<path fill-opacity=".14" d="M50 13.5Q62 20 62 38V62Q62 66 58 66H52Q55 60 55 40T50 13.5Z"/>` +
      `<path fill-opacity=".45" d="M15 66H24V71H15ZM48 66H57V71H48Z"/><circle cx="36" cy="6" r="2" fill-opacity=".6"/>`,
    light: `<path fill-opacity=".3" d="M14 58V38Q14 28 17.5 21.5Q19 31 18.5 40V58Z"/><path fill-opacity=".35" d="M31 11H41Q43 11 44 12.5H28Q29 11 31 11Z"/>`,
  },
  tree: {
    body: bodyOf(
      "M36 3L49 21H43.5L56 38H49L64 59H8L23 38H16L28.5 21H23Z",
    ),
    shade:
      `<path fill-opacity=".28" d="M28.5 21H43.5L46 24.5Q36 29 26 24.5ZM23 38H49L52 42.5Q36 48 20 42.5Z"/>` +
      `<path fill-opacity=".16" d="M36 3L49 21H43.5L56 38H49L64 59H44Q45 30 36 3Z"/>` +
      `<path fill-opacity=".75" d="M31 59H41V71H31Z"/>`,
    light:
      `<path fill-opacity=".28" d="M35 7L27 19H31Q34 13 35 7ZM29.5 24L21 36H26Q29 30 29.5 24ZM23 42L13 56.5H20Q24 50 23 42Z"/>` +
      `<g fill-opacity=".9"><circle cx="38" cy="17" r="2.3"/><circle cx="30" cy="33" r="2.6"/><circle cx="44" cy="35" r="2.6"/><circle cx="26" cy="52" r="2.8"/><circle cx="38" cy="50" r="2.8"/><circle cx="51" cy="54" r="2.8"/></g>`,
  },
  drum: {
    emblem: [36, 42],
    body: bodyOf(
      "M12 11Q12 5 36 5T60 11V25Q61.5 26 61.5 27.5T60 30V51Q61.5 52 61.5 53.5T60 56V65Q60 71 36 71T12 65V56Q10.5 55 10.5 53.5T12 51V30Q10.5 29 10.5 27.5T12 25Z",
    ),
    shade:
      `<ellipse cx="36" cy="11.5" rx="21" ry="4.3" fill-opacity=".32"/><ellipse cx="46" cy="11.5" rx="4" ry="1.7" fill-opacity=".6"/>` +
      `<path fill-opacity=".22" d="M10.8 29Q36 36 61.2 29Q61 30 60 30.5Q36 37.5 12 30.5Q11 30 10.8 29ZM10.8 55Q36 62 61.2 55Q61 56 60 56.5Q36 63.5 12 56.5Q11 56 10.8 55Z"/>` +
      `<path fill-opacity=".14" d="M52 6.6Q60 8.5 60 11V25Q61.5 26 61.5 27.5T60 30V51Q61.5 52 61.5 53.5T60 56V65Q60 68 52 69.7Z"/>`,
    light:
      `<path fill-opacity=".26" d="M15 18Q17 19 19.5 19.6V65Q16 64 15 63Z"/>`,
  },
  sack: {
    emblem: [36, 47],
    body: bodyOf(
      "M25 5Q30 8 33 5Q36 2 39 5Q42 8 47 5Q49 9 43 17Q44 19 43 21Q62 28 64 50Q65 71 52 71H20Q7 71 8 50Q10 28 29 21Q28 19 29 17Q23 9 25 5Z",
    ),
    shade:
      `<path fill-opacity=".45" d="M28.5 16.5H43.5V21.5H28.5Z"/>` +
      `<path fill-opacity=".14" d="M43 21Q62 28 64 50Q65 71 52 71H46Q58 66 56 48T43 21Z"/>` +
      `<path fill-opacity=".16" d="M36 21.5Q32 26 24 28.5Q31 23.5 32 21.5ZM37 21.5Q39 26 44 29.5Q41 24 40.5 21.5ZM33 8Q35 12 34 16.5H32Q33 12 31 9ZM41 9Q38 12 39 16.5H37Q37 11 39 7Z"/>`,
    light: `<path fill-opacity=".3" d="M24 28Q13 35 12.5 50Q12.5 58 15 62Q16 45 24 28Z"/>`,
  },
  branches: {
    emblem: null,
    body: `<g fill="none" stroke="#000" stroke-width="4.5" stroke-linecap="round"><path d="M27 69L33 47Q24 34 13 24M33 47Q31 30 28 13M36 47V9M39 47Q42 30 46 14M39 47Q49 33 59 25M45 69L39 47M36 69V47"/></g>
      <g>${[
        [13, 24, -45], [8, 34, -80], [21, 22, -10], [28, 11, -8], [20, 34, -75], [36, 9, 0], [30, 25, -40],
        [42, 25, 40], [47, 13, 12], [55, 22, 15], [59, 25, 50], [52, 34, 75], [64, 35, 85],
      ]
        .map(([x, y, a]) => `<path transform="translate(${x} ${y}) rotate(${a})" d="M0 7Q-6.5 0 0 -9Q6.5 0 0 7Z"/>`)
        .join("")}</g>`,
    shade:
      `<path fill-opacity=".6" d="M28 45H44Q46 45 46 47V51Q46 53 44 53H28Q26 53 26 51V47Q26 45 28 45Z"/>` +
      `<g fill="none" stroke="#000" stroke-opacity=".3" stroke-width="1.4" stroke-linecap="round">${[
        [13, 24, -45], [28, 11, -8], [36, 9, 0], [47, 13, 12], [59, 25, 50], [21, 22, -10], [55, 22, 15],
      ]
        .map(([x, y, a]) => `<path transform="translate(${x} ${y}) rotate(${a})" d="M0 5V-5"/>`)
        .join("")}</g>` +
      `<path fill-opacity=".18" d="M38 53H42L47.5 69Q46 72 43 69.5Z"/>`,
    light: `<path fill-opacity=".5" d="M29 47H43V48.6H29Z"/>`,
  },
  stall: {
    emblem: null,
    body: bodyOf(
      "M10 7H62L69 27Q69 33 63.5 33T58 28Q58 33 52.5 33T47 28Q47 33 41.5 33T36 28Q36 33 30.5 33T25 28Q25 33 19.5 33T14 28Q14 33 8.5 33T3 27ZM10 46H62V71H10Z",
    ),
    shade:
      `<path fill-opacity=".7" d="M9.5 32H13V46H9.5ZM59 32H62.5V46H59Z"/>` +
      `<path fill-opacity=".28" d="M10 46H62V50H10Z"/><path fill-opacity=".14" d="M52 50H62V71H52Z"/>` +
      `<path fill-opacity=".55" d="M17 46L18.5 37H25.5L27 46ZM31 46V41Q31 36 35 36T39 41V46ZM44 46V39H48V35H52V39H55V46Z"/>`,
    light:
      `<path fill-opacity=".85" d="M20.4 7H30.8L25 28Q25 33 19.5 33T14 28ZM41.2 7H51.6L58 28Q58 33 52.5 33T47 28Z"/>` +
      `<path fill-opacity=".3" d="M14 54H47V56.5H14ZM14 61H47V63.5H14Z"/>`,
  },
  pin: {
    emblem: [36, 28],
    // The emblem sits on the white disc and takes the colour of the bin.
    body: bodyOf("M36 2Q62 3 62 28Q62 45 36 69Q10 45 10 28Q10 3 36 2Z"),
    shade:
      `<ellipse cx="36" cy="68.5" rx="13" ry="2.7" fill-opacity=".3"/>` +
      `<path fill-opacity=".16" d="M46 4.2Q62 9 62 28Q62 45 36 69Q55 43 55 27T46 4.2Z"/>`,
    light: `<circle cx="36" cy="28" r="18.5"/><path fill-opacity=".28" d="M22 9.5Q13.5 15 13.5 28Q13.5 33 16 38Q14 20 22 9.5Z"/>`,
  },
};

const bag =
  "M8.4 2.6Q10.2 3.8 12 2.4Q13.8 3.8 15.6 2.6L14.3 6.2H9.7ZM9.6 7.4H14.4Q20.4 11 20.4 16.6Q20.4 21.6 16.4 21.6H7.6Q3.6 21.6 3.6 16.6Q3.6 11 9.6 7.4Z";

// 24 x 24
// A third of a circle with a head, clockwise
const arrow =
  "M4.9 8.1A8.2 8.2 0 0 1 15.4 4.5L16.7 1.9L20.1 8.9L12.6 10.4L13.9 7.6A4.8 4.8 0 0 0 7.7 9.8Z";
export const emblems = {
  bag: `<path d="${bag}"/>`,
  bag_clock:
    `<mask id="m"><rect width="24" height="24" fill="#fff"/><circle cx="17" cy="16.6" r="7.4" fill="#000"/></mask>` +
    `<path mask="url(#m)" d="${bag}"/>` +
    `<path fill-rule="evenodd" d="M17 10.8A5.8 5.8 0 1 1 17 22.4A5.8 5.8 0 1 1 17 10.8ZM16.1 12.8V17.3L19.4 19.2L20.3 17.7L17.9 16.3V12.8Z"/>`,
  paper:
    `<path fill-rule="evenodd" d="M4.5 2H14.5L19.5 7V20.5Q19.5 22 18 22H6Q4.5 22 4.5 20.5ZM7.4 9.8V11.8H16.6V9.8ZM7.4 13.7V15.7H16.6V13.7ZM7.4 17.6V19.4H13V17.6ZM7.4 5.2V7.2H11.5V5.2Z"/>`,
  leaf:
    `<path fill-rule="evenodd" d="M21.5 2.5Q22.5 13 17.5 17.5Q12.8 21.4 7.4 18.4L4.3 22L2.6 20.6L5.8 16.8Q3 11.5 7.3 7.4Q11.5 3.6 21.5 2.5ZM16.7 7.3Q10.5 10.3 7.3 16L8 16.6Q11.2 11.3 16.7 7.3Z"/>`,
  recycle: [0, 120, 240]
    .map((a) => `<path transform="rotate(${a} 12 12)" d="${arrow}"/>`)
    .join(""),
  bottle:
    `<path fill-rule="evenodd" d="M9.6 1.5H14.4V4H13.9V7.4Q17 9 17 12.4V20.5Q17 22.5 15 22.5H9Q7 22.5 7 20.5V12.4Q7 9 10.1 7.4V4H9.6ZM9 13.5V18.5H15V13.5Z"/>`,
  bin: `<path d="M9 2H15V4H20V7H4V4H9ZM5.4 8.5H18.6L17.5 20.5Q17.4 22 16 22H8Q6.6 22 6.5 20.5Z"/>`,
  tree: `<path d="M12 1.2L17.2 8H15L19.2 13.5H16.6L21.5 19.5H13.6V22.8H10.4V19.5H2.5L7.4 13.5H4.8L9 8H6.8Z"/>`,
  warning:
    `<path fill-rule="evenodd" d="M12 1.8Q13.1 1.8 13.7 2.9L22.6 19Q23.7 21.6 21 21.8H3Q.3 21.6 1.4 19L10.3 2.9Q10.9 1.8 12 1.8ZM10.5 8L11 14.8H13L13.5 8ZM12 16.2A1.5 1.5 0 1 0 12 19.2A1.5 1.5 0 1 0 12 16.2Z"/>`,
  diaper:
    `<path fill-rule="evenodd" d="M2 5H22Q23 5 22.9 6L22.4 10.5Q17 11.5 15.6 18.4Q15.4 19.4 14.4 19.4H9.6Q8.6 19.4 8.4 18.4Q7 11.5 1.6 10.5L1.1 6Q1 5 2 5ZM3.4 6.8V8.4H6.6V6.8ZM17.4 6.8V8.4H20.6V6.8Z"/>`,
  shears:
    `<path fill-rule="evenodd" d="M6 1.5L13.4 13L15 15.2A4 4 0 1 1 12.9 16.8L12 15.3L11.1 16.8A4 4 0 1 1 9 15.2L10.6 13ZM18 1.5L14.2 11.5L12.6 9ZM6.9 17A1.9 1.9 0 1 0 6.9 20.8A1.9 1.9 0 1 0 6.9 17ZM17.1 17A1.9 1.9 0 1 0 17.1 20.8A1.9 1.9 0 1 0 17.1 17Z"/>`,
  stall:
    `<path d="M4 2.5H20L22.8 8.6Q22.8 11.4 20.4 11.4T17.6 9.4Q17.6 11.4 14.8 11.4T12 9.4Q12 11.4 9.2 11.4T6.4 9.4Q6.4 11.4 3.6 11.4T1.2 8.6ZM3.6 13H5.6V15.5H18.4V13H20.4V22H3.6Z"/>`,
  question:
    `<path d="M12 2Q18.4 2 18.4 7.6Q18.4 10.6 15.6 12.6Q13.8 13.9 13.8 15.6H10.2Q10.2 12.4 12.6 10.6Q14.7 9.1 14.7 7.7Q14.7 5.3 12 5.3Q9.2 5.3 9 8.4H5.4Q5.6 2 12 2ZM12 17.4A2.3 2.3 0 1 1 12 22A2.3 2.3 0 1 1 12 17.4Z"/>`,
};

// 320 x 64, the houses behind the bins. One layer, two depths.
export const houses = `
  <g opacity=".42">
    <path d="M0 64V30L16 18L32 30V64ZM88 64V26L110 10L132 26V64ZM178 64V22H204V13H210V22H222V64ZM262 64V28L280 14L298 28V64Z"/>
    <circle cx="68" cy="44" r="14"/><circle cx="154" cy="44" r="13"/><circle cx="242" cy="42" r="15"/><circle cx="314" cy="44" r="14"/>
    <path d="M30 64V50H320V64Z"/>
  </g>
  <g opacity=".6">
    <path d="M14 64V40L36 22L43 28V21H49V33L58 40V64ZM120 64V42L144 24L168 42V64ZM204 64V36L212 27H246L254 36V64ZM286 64V44L305 30L320 41V64Z"/>
    <path d="M76 64V54Q68 52 68 44Q68 33 78 33T88 44Q88 52 80 54V64ZM184 64V55Q177 53 177 46Q177 37 186 37T195 46Q195 53 188 55V64ZM268 64V55Q261 53 261 46Q261 37 270 37T279 46Q279 53 272 55V64Z"/>
  </g>`;

// 64 x 48, waits on the kerb while there is nothing to collect. One layer.
export const cat = `
  <path d="M20 47Q14 47 15 40Q16 28 23 21Q20 16 21 9L22 2Q26 4 28.5 7.5H35.5Q38 4 42 2L43 9Q44 16 40 21Q46 28 47 40Q48 47 42 47Z"/>
  <path fill="none" stroke="#000" stroke-width="5" stroke-linecap="round" d="M42 44.5H52Q60 44 59 36Q58 31 54 30"/>`;

// 24 x 24, a tick for collections that are done.
export const check =
  `<path fill="none" stroke="#000" stroke-width="4.6" stroke-linecap="round" stroke-linejoin="round" d="M4 13L9.5 18.5L20 6"/>`;
