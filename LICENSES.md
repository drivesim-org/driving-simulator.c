# Licenses & Open Data Attributions

## Application Source Code

**DriveSim 2: Your Streets** is Free and Open Source Software licensed under the **GNU Affero General Public License v3.0 only (`AGPL-3.0-only`)**. See [`LICENSE`](LICENSE) for the full license text.

---

## Geospatial & Open Map Data

### 1. Official State of Hesse Open Geodata (HVBG — `dl-de/zero-2-0`)

3D map tiles for **Baunatal and Kassel (Hesse, Germany)** use official open geodata provided by the **Hessische Verwaltung für Bodenmanagement und Geoinformation (HVBG)** (`gds.hessen.de` / `opendata.hessen.de` / `inspire-hessen.de` / `geoportal.hessen.de`):

| Dataset | Description | Coordinate Reference | License |
| --- | --- | --- | --- |
| **HVBG DGM1** | Official 1 m airborne LiDAR bare-earth Digital Terrain Model (`he_dgm1`, INSPIRE WCS 2.0.1) | ETRS89 / UTM 32N (`EPSG:25832`), `DHHN2016_NH` | **Data licence Germany – Zero – Version 2.0 (`dl-de/zero-2-0`)** |
| **HVBG LoD2** | Official 3D Cadastral Building Model (`bu-core3d:Building` / CityGML LoD2 with true heights & roof shapes) | ETRS89 / UTM 32N (`EPSG:25832`), `DHHN2016_NH` | **Data licence Germany – Zero – Version 2.0 (`dl-de/zero-2-0`)** |
| **HVBG DOP20** | Official 20 cm Digital Orthophotos (`OI.OrthoimageCoverage` / `he_dop_rgb`, encoded to WebP ground textures) | Web Mercator (`EPSG:3857`) / `EPSG:25832` | **Data licence Germany – Zero – Version 2.0 (`dl-de/zero-2-0`)** |

**License reference:** [Data licence Germany – Zero – Version 2.0 (`dl-de/zero-2-0`)](https://www.govdata.de/dl-de/zero-2-0) — unrestricted commercial and non-commercial use, modification, redistribution, and integration without conditions, pursuant to § 18 HVGG (Hessisches Vermessungs- und Geoinformationsgesetz).

### 2. OpenStreetMap (`ODbL 1.0`)

Road networks, lane counts, speed limits, traffic signs, signals, crossings, public transit routes (`type=route`, `route=bus`/`tram`/`light_rail`, stops `Haltestellen`), landuse/vegetation, addresses, and POIs are derived from **OpenStreetMap** contributors via Geofabrik regional extracts:

- **Attribution:** `© OpenStreetMap contributors`
- **License:** [Open Database License (ODbL) v1.0](https://opendatacommons.org/licenses/odbl/1-0/)

### 3. Global Fallback Elevation & Live Weather

- **AWS Mapzen Terrarium DEM** (fallback elevation outside Hesse): public domain / open regional elevation aggregates (SRTM, GMTED, NED, ETOPO1).
- **Open-Meteo API** (optional real-time local weather): [CC-BY-4.0](https://open-meteo.com/en/terms).

---

## Third-Party Embedded C Libraries (`third_party/`)

All third-party libraries are permissively licensed and compatible with `AGPL-3.0-only`:

| Library | Purpose | License |
| --- | --- | --- |
| **cgltf** | glTF 2.0 (`.glb`) binary mesh parser | MIT |
| **jsmn** | Zero-allocation minimalist JSON parser | MIT |
| **stb_image** | PNG/JPEG image decoding | MIT / Public Domain |

---

## 3D Vehicle Assets, City Style Presets & Textures

- See [`assets/vehicles/LICENSES.md`](assets/vehicles/LICENSES.md) for complete provenance and debadging documentation for all Category B, BE, and C1/C 3D vehicle models, StVO signs, and textures.
- **Reusable `German City Style` Preset (`assets/styles/german_city_style.json`):** calibrated exclusively from open Wikimedia Commons (`CC BY-SA 4.0` / Public Domain) street photography and public German traffic-safety (DVR) engineering documentation (zero proprietary Street View imagery). Full open-photo attributions are recorded in [`docs/baunatal_visual_style.md`](docs/baunatal_visual_style.md).
