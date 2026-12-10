"""오프라인 지도 빌드 1단계: Natural Earth 육지 폴리곤을 내려받아 전장 투영 좌표로 변환한다.

출력: rings.bin (전장 좌표 미터, double) + manifest.json
이후 C++ 도구 realrts_mapbuild 가 rings.bin 을 래스터화하여 .rmap 패키지를 만든다.
"""
import argparse
import json
import math
import pathlib
import struct
import urllib.request

SOURCE_URL = "https://raw.githubusercontent.com/nvkelso/natural-earth-vector/v5.1.2/geojson/ne_50m_land.geojson"
EARTH_RADIUS_M = 6371008.8  # 평균 지구 반경 (구면 근사)
MAP_ID = "europe_aeqd"
MAP_VERSION = 1
CRS_TEMPLATE = "+proj=aeqd +lat_0={lat0} +lon_0={lon0} +R={r} +units=m"


def aeqd_forward(lat_deg, lon_deg, lat0_deg, lon0_deg):
    """구면 방위정거도법(Azimuthal Equidistant). 중심으로부터의 거리와 방위가 보존된다."""
    lat, lon = math.radians(lat_deg), math.radians(lon_deg)
    lat0, lon0 = math.radians(lat0_deg), math.radians(lon0_deg)
    dlon = lon - lon0
    cos_c = math.sin(lat0) * math.sin(lat) + math.cos(lat0) * math.cos(lat) * math.cos(dlon)
    cos_c = max(-1.0, min(1.0, cos_c))
    c = math.acos(cos_c)
    k = 1.0 if c < 1e-12 else c / math.sin(c)
    x = EARTH_RADIUS_M * k * math.cos(lat) * math.sin(dlon)
    y = EARTH_RADIUS_M * k * (math.cos(lat0) * math.sin(lat) - math.sin(lat0) * math.cos(lat) * math.cos(dlon))
    return x, y


def iter_rings(geojson):
    for feature in geojson["features"]:
        geom = feature["geometry"]
        polys = geom["coordinates"] if geom["type"] == "MultiPolygon" else [geom["coordinates"]]
        for poly in polys:
            for ring in poly:
                yield ring


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--lat0", type=float, default=50.0)
    ap.add_argument("--lon0", type=float, default=15.0)
    ap.add_argument("--extent-km", type=float, default=6200.0)
    ap.add_argument("--cache", default="data/raw/ne_50m_land.geojson")
    ap.add_argument("--out", default="data/build")
    args = ap.parse_args()

    cache = pathlib.Path(args.cache)
    if not cache.exists():
        cache.parent.mkdir(parents=True, exist_ok=True)
        print("download", SOURCE_URL)
        urllib.request.urlretrieve(SOURCE_URL, cache)
    geo = json.loads(cache.read_text(encoding="utf-8"))

    half = args.extent_km * 500.0  # km -> m, 절반
    margin = half * 0.05
    kept = []
    for ring in iter_rings(geo):
        pts = [aeqd_forward(lat, lon, args.lat0, args.lon0) for lon, lat in ring]
        xs = [p[0] for p in pts]
        ys = [p[1] for p in pts]
        if max(xs) < -half - margin or min(xs) > half + margin or max(ys) < -half - margin or min(ys) > half + margin:
            continue
        # 대척점 근처(거리 > 15,000 km)는 방위정거도법에서 크게 왜곡되므로 제외한다.
        if max(math.hypot(x, y) for x, y in pts) > 15_000_000.0:
            continue
        kept.append(pts)

    out = pathlib.Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    with open(out / "rings.bin", "wb") as f:
        crs_bytes = CRS_TEMPLATE.format(lat0=args.lat0, lon0=args.lon0, r=EARTH_RADIUS_M).encode("utf-8")
        map_id = MAP_ID.encode("utf-8")
        f.write(b"RRNG")
        f.write(struct.pack("<I", 1))  # rings.bin 포맷 버전
        f.write(struct.pack("<d", half))
        f.write(struct.pack("<I", len(map_id))); f.write(map_id)
        f.write(struct.pack("<I", MAP_VERSION))
        f.write(struct.pack("<I", len(crs_bytes))); f.write(crs_bytes)
        f.write(struct.pack("<I", len(kept)))
        for pts in kept:
            f.write(struct.pack("<I", len(pts)))
            for x, y in pts:
                f.write(struct.pack("<dd", x, y))

    crs = CRS_TEMPLATE.format(lat0=args.lat0, lon0=args.lon0, r=EARTH_RADIUS_M)
    manifest = {
        "map_id": MAP_ID,
        "map_version": MAP_VERSION,
        "source": {
            "name": "Natural Earth 1:50m Land",
            "version": "5.1.2",
            "url": SOURCE_URL,
            "source_crs": "EPSG:4326",
            "license": "Public Domain (naturalearthdata.com)",
        },
        "battlefield_crs": crs,
        "extent_m": [-half, -half, half, half],
        "ring_count": len(kept),
    }
    (out / "manifest.json").write_text(json.dumps(manifest, indent=2, ensure_ascii=False), encoding="utf-8")
    print(f"rings kept: {len(kept)}  crs: {crs}")


if __name__ == "__main__":
    main()
