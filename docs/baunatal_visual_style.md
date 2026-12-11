<!-- SPDX-License-Identifier: AGPL-3.0-only -->
# Visual Style Audit: Central Baunatal (`Marktplatz / Friedrich-Ebert-Allee / Altenbauna`)

**Target Pilot Area (~1.1 × 1.1 km):** `51.2505° N, 9.4060° E` to `51.2615° N, 9.4235° E`  
**Spawn Reference:** Friedrich-Ebert-Allee / Marktplatz / Rathaus, 34225 Baunatal (`51.255815° N, 9.413452° E`)  
**Reusable Preset ID:** `german-city` ([`german_city_style.json`](../assets/styles/german_city_style.json), [`city_style.c`](../src/render/city_style.c), [`city_style.py`](../tools/map-builder/city_style.py))

---

## 1. Open Street Photography & Engineering Sources (Zero Proprietary Street View)

All visual observations below were audited exclusively from open, permissively licensed photographs and public municipal engineering documentation — **no Google Street View or proprietary street imagery was used**:

| Reference | Location in Baunatal | License / Source | Key Visual Details Audited |
|---|---|---|---|
| **DVR *Gute Straßen in Stadt und Dorf — Baunatal*** | Friedrich-Ebert-Allee, Kirchbaunaer Straße, Heinrich-Nordhoff-Straße, Central Roundabout | Public German Road Safety Council engineering case study ([dvr.de](https://www.dvr.de/verkehrsinfrastruktur/gute-strassen-in-stadt-und-dorf/baunatal)) | Exact cross-section widths (`3.25 m` lanes, `2.50 m` paved *Mittelstreifen* median, `30 m` roundabout, `2.00 m` side-space *Radwege*, `2.50 m` *Gehwegplatten* sidewalks) |
| **`Bushaltestelle NVV Altenbauna Rathaus - Baunatal(1).JPG`** | Friedrich-Ebert-Allee / Rathaus (Altenbauna) | Public Domain (Wikimedia Commons) | Dark weathered asphalt, warm tan-grey cobblestone median strip with border blocks, bright white Kassel boarding curb, glazed aluminum NVV shelter with concrete/timber benches & blue timetable vitrine, 1960s/70s apartments with pebble-grey plaster & muted blue balconies |
| **`Bushaltestelle NVV Altenbauna Stadtmitte, Baunatal(1).JPG`** | Baunatal-Altenbauna Stadtmitte (Tram 5 + Bus hub) | Public Domain (Wikimedia Commons) | Twin `1.435 m` standard-gauge tram tracks on dark basalt ballast, overhead catenary wires, corrugated silver platform canopy, circular green/yellow `H` arch sign, dark NVV blue DFI signage, red *Klinker* brick church & garden walls, white/red pedestrian railings |
| **`Tramhaltestelle Kleingartenverein, 1, Baunatal, Landkreis Kassel.jpg`** | Altenbauna Tram 5 corridor | CC BY-SA 4.0 (Wikimedia Commons) | KVG Tram Line 5 in KVG sky blue (`#2D85C5`) with glowing amber LED destination matrix, tall galvanized catenary masts & span arms, concrete slab platform with light granite coping, blue NVV DFI pillar, varied deciduous woodland/hedgerow palette |
| **`Bushaltestelle Parkstadion, 1, Stadtmitte, Baunatal, Landkreis Kassel.jpg`** | Stadtmitte / Parkstadion | CC BY-SA 4.0 (Wikimedia Commons) | Sunlit weathered cool-slate asphalt (`#464A50`–`#585C62`), crisp white edge/center markings, tall slender galvanized curved-head LED streetlamp, steel-framed glass shelter, modern concrete/ochre civic facade, tall multi-lobed bright-to-deep green oak/linden trees |
| **`Baunsbergschule 2026 01.jpg`** | Altenbauna | CC BY-SA 4.0 (Wikimedia Commons) | Warm cream-sandstone Hessian plaster (`#E6DEC8`), North Hessian red-brown *Buntsandstein* stone plinth (`#6A4B3D`), crisp white multi-pane frames with terracotta reveals, brown-red clay *Ziegel* roof tiles (`#744234`), grey interlocking concrete pavers (`#888682`) |
| **`Altenritter Straße 1, 1, Altenbauna, Baunatal, Landkreis Kassel.jpg`** | Historic Altenbauna core | CC BY-SA 4.0 (Wikimedia Commons) | Exposed North Hessian red *Klinker* brick (`#8A4535`), cream plaster infill, warm terracotta clay *Ziegel* roof (`#A8523A`), hazy wooded Habichtswald hills in background |
| **HVBG Open Data (DGM1, LoD2, DOP20)** | Entire Baunatal & Kassel region | `dl-de/zero-2-0` (Hessische Verwaltung für Bodenmanagement und Geoinformation, `gds.hessen.de`) | 1 m bare-earth LiDAR terrain, exact cadastral 3D building footprints/heights/roof shapes, 20 cm aerial orthophotos |

---

## 2. Building Architecture & Facade Palette

Central Baunatal (founded 1964–1966 around the historic village of Altenbauna) combines **post-war modern civic/commercial buildings** around Marktplatz and Rathaus with **traditional North Hessian residential homes** in surrounding Altenbauna neighborhoods.

### 2.1 Wall Materials & Colors
- **Residential Warm Hessian Plaster (*Putz*, ~72% of residential stock):**
  - Warm cream-sandstone: `#EAE3D4`, `#E4DAC9`, `#F0ECE4`
  - Soft warm ochre / beige: `#DFD0B8`, `#E8D8BE`
  - Cool light pebble-grey (1960s/70s Altenbauna apartment blocks): `#D1D0CB`, `#C9C8C3`
  - Subtle fine mineral stucco grain (`6–12 mm` aggregate feel) with gentle vertical weathering below sills and eaves.
- **North Hessian Exposed Brick (*Klinker*, ~28% of residential & historic stock):**
  - Warm terracotta *Klinker*: `#9A5542`
  - Deep red-brown *Klinker*: `#87483A`
  - Muted buff-ochre *Klinker*: `#B0886B`
  - Standard German NF running bond (`240 × 71 mm`) with recessed light-grey cement mortar (`#B2ADA5`).
- **Town-Center Commercial / Mixed-Use (*Marktplatz / Friedrich-Ebert-Allee*):**
  - Ground floor (`0.2–3.4 m`): wide aluminum-framed **glass *Schaufenster* shopfronts** (`#27384A` dark tinted interior depth with Fresnel sky reflection), dark slate-anthracite or muted signage fascia band (`#2E353E`), subtle projecting awning shadow below fascia.
  - Upper floors: light plaster/concrete (`#D9DCE0`, `#E5E1D8`, `#CFD4D9`) with crisp white or dark-anthracite window bands and subtle balcony parapet accents (`#6D8FA8` / `#C7CBD0`).
- **Civic / Public (*Rathaus, Baunsbergschule, Kulturhalle*):**
  - Structured sandstone/limestone plaster or exposed concrete (`#DDD6C8`, `#C8C7C1`, `#D6C8B4`) with warm ochre or grey structural pilasters and disciplined rhythmic glazing.
- **Basement Plinth (*Kellersockel*, lower `0.45–0.85 m`):**
  - North Hessian red-brown *Buntsandstein* or grey quarry-stone ashlar (`#5C4940` / `#5A5C5E`) keeping ground-floor windows cleanly above sloped terrain.
- **Windows (*Kippfenster*) & Ambient Occlusion:**
  - Recessed `12–18 cm` dark wall reveals casting top/side AO shadows, crisp white (`#EFEFED`) or dark anthracite (`#33383F`) window frames, center vertical mullion, light granite/aluminum sills (`#8E9296`), and view-dependent **Fresnel sky reflection** (dark interior at straight-on incidence, bright sky reflection at grazing driving angles).
  - Soft contact ambient occlusion at building base (`0.0–0.45 m`), under overhanging roof eaves (`0.0–0.65 m`), and along inner reveals.

### 2.2 Roof Types & Palette (HVBG LoD2 Exact Shapes)
- **Classic German Clay Tile (*Tonziegel / Frankfurter Pfanne*):**
  - Terracotta red: `#9E4C35`
  - Weathered brown-red (as on Baunsbergschule): `#784336`
  - Deep russet clay: `#8A3F2D`
- **Anthracite / Slate Tile (*Anthrazit-Betondachstein*, very common on 1960s–2020s Baunatal homes):**
  - Charcoal slate: `#3B3F46`, `#4A4D53`
- **Flat Civic / Commercial Roofs (*Flachdach*, Rathaus, Marktplatz shops, industrial halls):**
  - Washed grey bitumen / river-gravel ballast (`#6E7277`) enclosed by a crisp `0.35 m` raised **parapet coping rim** (`#8F9398`) so flat buildings read as authentic German architecture rather than flat-topped primitives.
- **Eaves Overhang:** `0.30 m` outward overhang on pitched roofs casting subtle underside shadow onto upper facade walls.

---

## 3. Roads, Medians, Cycleways, Sidewalks & Markings

### 3.1 Carriageway Surfaces
- **Urban Arterial Asphalt (*Friedrich-Ebert-Allee, Kirchbaunaer Str., Heinrich-Nordhoff-Str.*):**
  - Sunlit weathered cool-slate asphalt `#42464C` (base shader albedo `0.28, 0.29, 0.31`, never flat pitch-black), multi-scale mineral aggregate noise, darker polished dual tire tracks per lane, subtle longitudinal bitumen maintenance seams, and wet-weather puddle Fresnel reflections.
- **Residential Street Asphalt:** slightly lighter weathered grey `#4E5258` (albedo `0.32, 0.33, 0.35`).
- **Living Streets (*Verkehrsberuhigter Bereich*) & Marktplatz Plazas:**
  - Warm grey-beige interlocking concrete pavers (*Betonpflaster*, `#8D8981`) with crisp mortar joints.

### 3.2 Baunatal Cross-Section Signature Details
- **Flush Paved Central Median (*Mittelstreifen*, `1.6–2.5 m` wide on main arteries):**
  - Warm grey-tan rectangular cobblestone pavers (`#9C9484` / `#8C8577`) flanked by twin smooth light-grey concrete border rows (`#AEA79A`), visually dividing opposing traffic lanes on Friedrich-Ebert-Allee.
- **Side-Space Cycleways (*Radwege*, `1.35–2.00 m` along major arteries):**
  - Muted terracotta-red brick/asphalt surface (`#8F5347`) separating bicycle lanes cleanly between the kerb safety strip and pedestrian pavement.
- **Granite Drainage Gutter (*Bordrinne*, `0.30 m`) & Kerbstones (*Bordsteine*, `0.18 m` wide × `0.12 m` high):**
  - Flush cobbled granite drainage channel (`#6E706E`) directly along the asphalt edge, stepping up to `1.0 m` jointed crystalline granite kerbstones (`#9A9B98`).
- **Concrete Slab Sidewalks (*Gehwegplatten*, `1.60–2.50 m`):**
  - `45 × 45 cm` light neutral-grey concrete paving slabs (`#A9A7A1`) with bevelled seams and per-slab tonal variation.

### 3.3 StVO Road Markings
- **Thermoplastic White Paint (`#E8EAEC` — crisp, slightly weathered, never neon):**
  - Edge lines (*Fahrbahnbegrenzung Z. 295*): `0.12 m`
  - Dashed centerlines (*Leitlinie Z. 340*): `3.0 m` dash / `3.0 m` gap, `0.12 m` wide
  - Double solid arterial dividers on 4-lane roads without paved medians
  - Zebra crossings (*Fußgängerüberweg Z. 293*): `0.50 m` bars on `1.0 m` pitch, `3.2 m` long
  - Stop lines (*Haltlinie Z. 294*): `0.48 m` thick bar ahead of traffic lights & STOP signs
  - **Lane Direction Arrows (*Pfeilmarkierung Z. 297*):** crisp straight, straight+right, and straight+left arrows before intersections and periodically along arterials.

---

## 4. Public Transit (KVG Tram 5 & NVV Stops), Streetlamps, Furniture & Greenery

### 4.1 KVG Tram Line 5 & NVV Haltestellen
- **Tram 5 Tracks (`railway=tram`):** `1.435 m` standard-gauge bright steel rails on dark timber/concrete sleepers (`1.4 m` spacing) and dark basalt ballast (`#4E4D4B`), lined with slender galvanized tubular **catenary masts & overhead wire cross-arms** every `~32 m`.
- **NVV/KVG Bus & Tram Stops:**
  - Raised white **Kassel/Kapbordstein** boarding edge (`+0.16 m`, `#D8D6D0`) with textured tactile guidance line.
  - Cantilevered galvanized aluminum **glazed passenger shelter (*Wartehäuschen*)** with ribbed silver roof (`#B6BEC4`), tinted tempered glass back/side walls with horizontal white safety strips, concrete/timber slat bench, and blue-framed NVV timetable vitrine (`#235496`).
  - Classic green/yellow circular/framed **`H` stop mast** + double-sided dark-anthracite **NVV/KVG electronic DFI departure pillar** with glowing amber LED timetable rows.

### 4.2 Streetlamps, Railings & StVO Signs
- **Modern German Streetlamps (*Straßenlaternen*):** `6.5 m` slender tapered galvanized steel pole (`#8A9096`), angled curved outreach arm (`1.4 m`), sleek low-profile grey LED head with warm-white lens diffuser (`28–32 m` spacing along urban roads).
- **Roadside Safety Railings (*Absperrgeländer*) & Bollards (*Poller*):** white-and-red striped steel pedestrian barriers near transit stops/crossings and dark anthracite/reflective bollards bordering plazas.
- **StVO Traffic Signs:** galvanized `2.5 m` tubular posts with crisp reflective DE StVO faces (`205, 206, 215, 220, 267, 274, 274.1, 306, 325.1, 350`).

### 4.3 Urban & Woodland Trees (Non-Uniform Organic Species)
- **Zero uniform green balls:** every tree species uses asymmetric multi-lobe organic foliage clusters (`5–7` varied overlapping sub-crowns + forked upper branches + bark root flare + internal canopy AO) combined with per-instance aspect ratio, height (`0.72×–1.42×`), rotation, and natural European hue variation:
  - **Urban Avenue Linden / Maple (*Linde / Ahorn*):** tall `3.6 m` clear trunk with layered rounded-oval multi-lobe summer green canopy (`#3B6E2C` – `#528538`).
  - **Hessian Oak / Beech (*Eiche / Buche*):** broad, irregular spreading multi-cluster crown (`#2E5B26` – `#497631`).
  - **Habichtswald Spruce / Pine (*Fichte / Kiefer*):** tiered asymmetric evergreen whorls (`#214726` – `#2F5830`).
  - **Roadside Ornamental Shrubs / Hedges:** low multi-cluster olive-emerald greenery (`#38632B`).

---

## 5. Natural North European Daytime Lighting & Atmosphere

To avoid a flat or "toy-like" miniature look at driver eye level:
- **Sky Dome:** Natural Central European clear-to-partly-cloudy sky — azure zenith (`#487AB5`), pale cool-silver horizon (`#CBDCEB`), subtle warm sun-side horizon scattering, and soft high-altitude cumulus wisps.
- **Hemisphere Ambient + Soft Sun:** Warm-neutral daylight sun (`#FFF7EA`) with 9-tap soft PCF directional shadows (`0.32` cool sky-lit shadow floor), upper cool sky fill (`#94AED1`), and lower warm muted ground bounce (`#857E74`).
- **Aerial Perspective:** Smooth height-aware horizon mist with gentle distance desaturation (`up to 26%` at far range), softly fading distant buildings and Habichtswald ridges into the horizon.
- **Tone Balance:** Gentle ACES-inspired filmic highlight rolloff preserving sunlit plaster warmth, deep asphalt grounding, and crisp legibility of StVO signs & LED transit displays without harsh saturation clipping.

---

## 6. Scaling to Other German Cities

All parameters above are encapsulated in the reusable **`German City Style`** preset:
- **Map Builder:** `python3 tools/map-builder/fetch_osm.py --style german-city --osm <region.osm> ...` (supports `--pilot-baunatal` for the 1.1×1.1 km reference square or any `--bbox` for Kassel, Frankfurt, Munich, Hamburg, etc.).
- **C23 Engine & Shaders:** [`src/render/city_style.h`](../src/render/city_style.h) / [`src/render/city_style.c`](../src/render/city_style.c) drive [`road_mesh.c`](../src/map/road_mesh.c), [`renderer.c`](../src/render/renderer.c), [`shaders.c`](../src/render/shaders.c), and [`sun.c`](../src/core/sun.c) from the same calibrated preset.
