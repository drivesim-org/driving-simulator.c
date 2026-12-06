/* SPDX-License-Identifier: AGPL-3.0-only */
/* DriveSim 2: Your Streets — Binary .dsmt v1 map tile format specification
 *
 * Shared directly between the C23 WASM client and the native C23 Map Builder.
 * All multi-byte integers and IEEE-754 floats are stored in little-endian order.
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
} ds_road_flags_t;

typedef enum : uint8_t {
    DS_ROOF_FLAT = 0,
    DS_ROOF_GABLED = 1,
    DS_ROOF_HIPPED = 2,
    DS_ROOF_PYRAMIDAL = 3,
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
} ds_tile_data_t;

uint32_t ds_crc32(const uint8_t *data, size_t len);
ds_result_t ds_tile_parse(const uint8_t *buf, size_t len, ds_tile_data_t *out);
ds_result_t ds_tile_serialize(const ds_tile_data_t *tile, uint8_t **out_buf, size_t *out_len);
void ds_tile_free(ds_tile_data_t *tile);
const char *ds_tile_str(const ds_tile_data_t *tile, uint32_t offset);

#endif /* DRIVESIM_MAP_DSMT_FORMAT_H */
