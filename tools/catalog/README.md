# Embedded sky catalog

`source/` preserves the GeoJSON inputs from [d3-celestial by Olaf Frohn](https://github.com/ofrohn/d3-celestial),
revision `7e720a3de062059d4c5400a379146a601d9010e0`.

- `stars.6.json`: 5,044 stars, including coordinates, visual magnitude and B-V color index.
- `constellations.lines.json`: 743 figure segments, including the two parts of Serpens.
- `constellations.json`: constellation names and label anchors, with 89 entries for 88 constellations.
- `revision.txt`: the pinned source commit.

See the upstream [GeoJSON format documentation](https://github.com/ofrohn/d3-celestial/blob/master/data/readme.md).

Upstream credits star positions to **XHIP: An Extended Hipparcos Compilation**,
Anderson E., Francis C. (2012), VizieR V/137D. Constellation names and figures come
from IAU material, with label placement and line modifications by Olaf Frohn.
See [upstream sources](https://github.com/ofrohn/d3-celestial#files).

The data uses J2000 equatorial positions. Longitude is right ascension in degrees,
wrapped to [-180, 180]; latitude is declination. These are astronomical atlas
coordinates, not azimuth and altitude for an observer's location and current time.

## Regenerate offline

From the repository root, with Python 3 and no third-party packages:

```sh
python tools/catalog/generate.py
```

The generator writes `Planetarium/CatalogData.h`. It converts positions to signed 16-bit
unit vectors, keeps magnitudes in tenths, maps B-V indices to three display color
families, deduplicates figure vertices, and reduces names to ASCII for the small font.
The sky renderer selects its magnitude threshold at runtime.

No network access is needed to regenerate or build the project. Original data is
stored alongside the generator so a future upstream change cannot silently alter
an existing build.

Catalog inputs and derived data retain the [BSD-3-Clause license](LICENSE), also
copied to `Planetarium/Catalog-LICENSE.txt` for sketch distribution.
