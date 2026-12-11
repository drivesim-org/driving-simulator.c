/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Binary .dsmt v1 map tile format specification
 *
 * Shared directly between the C23 WASM client and the native C23 Map Builder.
 * All multi-byte integers and IEEE-754 floats are stored in little-endian order.
 * Supports core v0.1.0 chunks (STRT, ROAD, BLDG, SIGN, TLGT, XING) and optional
 * v0.2.0+ chunks (DEMH, VEGT, PROP, POIS, PTST).
 */

#ifndef DRIVESIM_MAP_DSMT_FORMAT_H
#define DRIVESIM_MAP_DSMT_FORMAT_H

#include "core/types.h"

#define DSMT_MAGIC_0 'D'
#define DSMT_MAGIC_1 'S'
#define DSMT_MAGIC_2 'M'
#define DSMT_MAGIC_3 'T'
#define DSMT_FORMAT_VERSION 1U
#define DSMT_HEADER_SIZE 64U
#define DSMT_CHUNK_ENTRY_SIZE 16U

/* Reference sea-level offset subtracted from absolute DEM elevations (m) to keep GPU Y near 0. */
#define DS_ELEV_REF_M 200.0f

typedef enum : uint16_t {
    DSMT_FLAG_HAS_DEMH = 1U << 0,
    DSMT_FLAG_HAS_PTST = 1U << 1,
    DSMT_FLAG_CONFORMED_DEM = 1U << 2, /* Road-corridor conformed DEMH + globally smoothed road Y */
    DSMT_FLAG_HVBG_TERRAIN = 1U << 3,  /* v0.6.2+ HVBG DGM1 terrain with +0.08m ground road binding */
    DSMT_FLAG_HAS_PTSH = 1U << 4,      /* v0.6.3+ GTFS/NVV timetable & stop DFI departure chunk */
} ds_dsmt_header_flags_t;

typedef enum : uint8_t {
    DS_ROAD_UNKNOWN = 0,
    DS_ROAD_MOTORWAY = 1,
    DS_ROAD_TRUNK = 2,
    DS_ROAD_PRIMARY = 3,
    DS_ROAD_SECONDARY = 4,
    DS_ROAD_TERTIARY = 5,
    DS_ROAD_RESIDENTIAL = 6,
    DS_ROAD_LIVING_STREET = 7,
    DS_ROAD_UNCLASSIFIED = 8,
    DS_ROAD_SERVICE = 9,
    DS_ROAD_PEDESTRIAN = 10,
} ds_road_class_t;

typedef enum : uint8_t {
    DS_SURF_ASPHALT = 0,
    DS_SURF_COBBLESTONE = 1,
    DS_SURF_PAVING = 2,
    DS_SURF_GRAVEL = 3,
} ds_surface_t;

typedef enum : uint16_t {
    DS_ROAD_FLAG_ONEWAY = 1U << 0,
    DS_ROAD_FLAG_ROUNDABOUT = 1U << 1,
    DS_ROAD_FLAG_BRIDGE = 1U << 2,
    DS_ROAD_FLAG_TUNNEL = 1U << 3,
    DS_ROAD_FLAG_SIDEWALK_L = 1U << 4,
    DS_ROAD_FLAG_SIDEWALK_R = 1U << 5,
    DS_ROAD_FLAG_CURBS = 1U << 6,
    DS_ROAD_FLAG_PRIORITY = 1U << 7,
    DS_ROAD_FLAG_LIT = 1U << 8,
    DS_ROAD_FLAG_RAMP = 1U << 9,       /* Elevated bridge/overpass approach ramp */
    DS_ROAD_FLAG_MEDIAN = 1U << 10,    /* v0.6.7+ Flush German paved cobblestone Mittelstreifen median */
    DS_ROAD_FLAG_CYCLEWAY_L = 1U << 11,/* v0.6.7+ Dedicated German red/paved side-space Radweg (left) */
    DS_ROAD_FLAG_CYCLEWAY_R = 1U << 12,/* v0.6.7+ Dedicated German red/paved side-space Radweg (right) */
} ds_road_flags_t;

typedef enum : uint8_t {
    DS_ROOF_FLAT = 0,
    DS_ROOF_GABLED = 1,
    DS_ROOF_HIPPED = 2,
    DS_ROOF_PYRAMIDAL = 3,
    DS_ROOF_SHED = 4,
} ds_roof_shape_t;

typedef enum : uint8_t {
    DS_SIGN_GENERIC = 0,
    DS_SIGN_STOP = 1, /* DE:206 */
    DS_SIGN_GIVE_WAY = 2, /* DE:205 */
    DS_SIGN_PRIORITY = 3, /* DE:306 */
    DS_SIGN_SPEED_LIMIT = 4, /* DE:274 */
    DS_SIGN_ZONE_30 = 5, /* DE:274.1 */
    DS_SIGN_LIVING_STREET = 6, /* DE:325.1 */
    DS_SIGN_ZEBRA = 7, /* DE:350 */
    DS_SIGN_ROUNDABOUT = 8, /* DE:215 */
    DS_SIGN_ONEWAY = 9, /* DE:220 */
    DS_SIGN_NO_ENTRY = 10, /* DE:267 */
    DS_SIGN_TOWN_SIGN = 11, /* DE:310 */
} ds_sign_kind_t;

typedef enum : uint8_t {
    DS_TLIGHT_STANDARD_3 = 0,
    DS_TLIGHT_PEDESTRIAN = 1,
    DS_TLIGHT_ARROW_LEFT = 2,
    DS_TLIGHT_ARROW_RIGHT = 3,
} ds_tlight_type_t;

typedef enum : uint8_t {
    DS_XING_ZEBRA = 0,
    DS_XING_SIGNALIZED = 1,
    DS_XING_STOP_LINE = 2,
    DS_XING_GIVE_WAY_LINE = 3,
} ds_xing_kind_t;

typedef enum : uint8_t {
    DS_VEGT_BROADLEAF = 0,
    DS_VEGT_CONIFER = 1,
    DS_VEGT_SHRUB = 2,
    DS_VEGT_STREET_TREE = 3,
    DS_VEGT_KIND_COUNT = 4,
} ds_vegt_kind_t;

typedef enum : uint8_t {
    DS_PROP_STREET_LAMP = 0,
    DS_PROP_LEITPFOSTEN = 1,
    DS_PROP_LEITPLANKE = 2,
    DS_PROP_RAILING = 3, /* v0.6.7+ German urban white/red pedestrian guardrail (Absperrgeländer) */
    DS_PROP_BOLLARD = 4, /* v0.6.7+ German urban plaza/corner bollard (Poller) */
} ds_prop_kind_t;

typedef enum : uint8_t {
    DS_POI_FUEL = 0, /* Gas stations & EV charging */
    DS_POI_SHOP = 1, /* Shops & supermarkets */
    DS_POI_SCHOOL = 2, /* Schools & kindergartens */
    DS_POI_SPORTS = 3, /* Playgrounds, sports halls, pools */
    DS_POI_PARKING = 4, /* Parking lots & garages */
    DS_POI_HEALTH = 5, /* Hospitals & pharmacies */
    DS_POI_FOOD = 6, /* Cafes & restaurants */
    DS_POI_GOV = 7, /* Town halls & public offices */
    DS_POI_LANDMARK = 8, /* Sights, museums, castles */
    DS_POI_CAT_COUNT = 9,
} ds_poi_cat_t;

/* Bit 9 of poi_filter_mask controls Public Transit Stops (bus & tram Haltestellen), ON by default in v0.6.4+. */
#define DS_POI_MASK_TRANSIT (1U << 9)
#define DS_POI_MASK_ALL     0x3FFU

typedef struct {
    uint16_t version;
    uint16_t flags;
    uint8_t zoom;
    char country_iso[4];
    uint32_t tile_x;
    uint32_t tile_y;
    double origin_lat;
    double origin_lon;
    float min_x;
    float max_x;
    float min_z;
    float max_z;
    uint32_t chunk_count;
    uint32_t payload_crc32;
} ds_dsmt_header_t;

typedef struct {
    uint64_t osm_id;
    uint32_t name_off;
    uint32_t ref_off;
    uint32_t first_pt;
    uint32_t pt_count;
    ds_road_class_t road_class;
    ds_surface_t surface;
    uint8_t lanes_fwd;
    uint8_t lanes_bwd;
    uint16_t speed_limit_kmh;
    uint16_t flags;
    float width_m;
} ds_dsmt_road_t;

typedef struct {
    float x;
    float y;
    float z;
} ds_dsmt_pt3_t;

typedef struct {
    float x;
    float z;
} ds_dsmt_pt2_t;

typedef struct {
    uint32_t first_pt;
    uint32_t pt_count;
    float base_y;
    float height_m;
    uint8_t levels;
    ds_roof_shape_t roof_shape;
    uint8_t bldg_type;
    uint8_t flags;
    uint32_t color_rgb;
    uint32_t name_off;
} ds_dsmt_bldg_t;

typedef struct {
    float x;
    float y;
    float z;
    float yaw_rad;
    uint32_t code_off;
    int16_t param;
    ds_sign_kind_t kind;
    uint8_t flags;
} ds_dsmt_sign_t;

typedef struct {
    float x;
    float y;
    float z;
    float yaw_rad;
    uint32_t intersection_id;
    uint8_t phase_group;
    ds_tlight_type_t signal_type;
} ds_dsmt_tlight_t;

typedef struct {
    float x;
    float y;
    float z;
    float yaw_rad;
    float width_m;
    ds_xing_kind_t kind;
} ds_dsmt_xing_t;

typedef struct {
    float x;
    float y;
    float z;
    float scale;
    float yaw_rad;
    ds_vegt_kind_t kind;
} ds_dsmt_vegt_t;

typedef struct {
    float x;
    float y;
    float z;
    float yaw_rad;
    ds_prop_kind_t kind;
} ds_dsmt_prop_t;

typedef enum : uint8_t {
    DS_PT_BUS = 0,
    DS_PT_TRAM = 1,
} ds_pt_kind_t;

typedef enum : uint8_t {
    DS_PT_FLAG_DEDICATED_TRACK = 1U << 0, /* Real railway=tram / light_rail steel rails */
    DS_PT_FLAG_ONEWAY = 1U << 1,          /* Directed OSM route relation */
} ds_pt_flags_t;

typedef struct {
    uint32_t ref_off;     /* OSM route ref ("5", "51", "61", "62") */
    uint32_t dest_off;    /* OSM route headsign/to ("Baunatal", "Großenritte") */
    uint32_t first_pt;    /* Index into pt_pts[] */
    uint32_t pt_count;    /* Number of 3D polyline points */
    uint16_t headway_s;   /* Scheduled interval in seconds */
    ds_pt_kind_t kind;    /* Bus or Tram */
    uint8_t flags;        /* ds_pt_flags_t */
    uint32_t color_rgb;   /* Route livery/line color (0xRRGGBB) */
} ds_dsmt_pt_route_t;

typedef struct {
    float x;
    float y;
    float z;
    float yaw_rad;
    uint32_t name_off;    /* OSM Haltestelle stop name */
    ds_pt_kind_t kind;    /* Bus or Tram stop */
    uint8_t flags;        /* bit 0: has passenger shelter */
} ds_dsmt_pt_stop_t;

/* v0.6.3 Optional Public Transit Schedule (PTSH) chunk:
 * Parallel 1:1 schedule metadata for each tile->pt_routes[i] plus per-stop scheduled departures
 * powering schedule-driven bus/tram motion and electronic DFI stop departure displays.
 */
typedef struct {
    uint32_t route_uid;       /* Stable global route-direction hash (kind|ref|dest|dir) */
    uint16_t first_dep_s;     /* Scheduled phase offset in [0 .. headway_s) from midnight */
    uint16_t night_headway_s; /* Evening/night interval (20:00..06:00), e.g. 1800s */
    uint16_t start_time_s;    /* Scheduled travel time (s) from route origin to pt_route start */
    uint16_t end_time_s;      /* Scheduled travel time (s) from route origin to pt_route end */
    uint16_t total_time_s;    /* Total end-to-end trip duration (s) along full route */
    uint16_t reserved;
} ds_dsmt_pt_sched_t;

typedef struct {
    uint32_t stop_idx;        /* Index into tile->pt_stops[] */
    uint32_t route_uid;       /* Matches ds_dsmt_pt_sched_t.route_uid */
    uint32_t ref_off;         /* Route number string offset ("5", "51", "61") */
    uint32_t dest_off;        /* Destination headsign string offset ("Baunatal", "Großenritte") */
    uint16_t headway_s;       /* Daytime scheduled interval (s), e.g. 900 (15 min) */
    uint16_t night_headway_s; /* Evening/night scheduled interval (s), e.g. 1800 (30 min) */
    uint16_t arrival_phase_s; /* Scheduled arrival time-of-day modulo headway_s (s) */
    ds_pt_kind_t kind;        /* Bus or Tram */
    uint8_t flags;            /* Reserved / direction flags */
} ds_dsmt_pt_stop_dep_t;

typedef struct {
    float x;
    float y;
    float z;
    uint32_t name_off;
    ds_poi_cat_t category;
} ds_dsmt_poi_t;

typedef struct {
    ds_dsmt_header_t header;

    char *strings;
    uint32_t strings_len;

    ds_dsmt_road_t *roads;
    uint32_t road_count;
    ds_dsmt_pt3_t *road_pts;
    uint32_t road_pt_count;

    ds_dsmt_bldg_t *bldgs;
    uint32_t bldg_count;
    ds_dsmt_pt2_t *bldg_pts;
    uint32_t bldg_pt_count;

    ds_dsmt_sign_t *signs;
    uint32_t sign_count;

    ds_dsmt_tlight_t *tlights;
    uint32_t tlight_count;

    ds_dsmt_xing_t *xings;
    uint32_t xing_count;

    /* Optional v0.2.0 DEM terrain elevation grid (meters relative to DS_ELEV_REF_M). */
    uint16_t dem_w;
    uint16_t dem_h;
    float *dem_heights; /* dem_w * dem_h */

    /* Optional v0.2.0 GPU-instanced vegetation, street furniture props, and POIs. */
    ds_dsmt_vegt_t *vegts;
    uint32_t vegt_count;

    ds_dsmt_prop_t *props;
    uint32_t prop_count;

    ds_dsmt_poi_t *pois;
    uint32_t poi_count;

    /* Optional v0.6.0 Public Transit (PTST) real OSM/GTFS routes, tram tracks & stops. */
    ds_dsmt_pt_route_t *pt_routes;
    uint32_t pt_route_count;
    ds_dsmt_pt3_t *pt_pts;
    uint32_t pt_pt_count;
    ds_dsmt_pt_stop_t *pt_stops;
    uint32_t pt_stop_count;

    /* Optional v0.6.3 Public Transit Schedule (PTSH) timetable & DFI stop departure tables. */
    ds_dsmt_pt_sched_t *pt_scheds;
    uint32_t pt_sched_count;
    ds_dsmt_pt_stop_dep_t *pt_stop_deps;
    uint32_t pt_stop_dep_count;
} ds_tile_data_t;

uint32_t ds_crc32(const uint8_t *data, size_t len);
ds_result_t ds_tile_parse(const uint8_t *buf, size_t len, ds_tile_data_t *out);
ds_result_t ds_tile_serialize(const ds_tile_data_t *tile, uint8_t **out_buf, size_t *out_len);
void ds_tile_free(ds_tile_data_t *tile);
const char *ds_tile_str(const ds_tile_data_t *tile, uint32_t offset);

/* Bilinearly samples terrain elevation (meters relative to DS_ELEV_REF_M) and optional
 * slope gradients (dh/dx, dh/dz) at local tile coordinates (lx, lz). Returns 0 if no DEMH.
 */
float ds_tile_sample_elev(
    const ds_tile_data_t *tile,
    float lx,
    float lz,
    float *out_dh_dx,
    float *out_dh_dz
);

#endif /* DRIVESIM_MAP_DSMT_FORMAT_H */
