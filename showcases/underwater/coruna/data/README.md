# A Coruña seabed and temperature data

Both replays use the 16 m GeoTIFF of [IHM MBAR24, ES400412, Aproches de las rías de Ferrol y La Coruña](https://cdihm.cnig.es/CentroDescargasIHM/detalleArchivo?sec=2066). The 2024 edition covers the ship track, both transmitter sites and the direct paths to the ship. The 32 m product has coarser spacing and is unnecessary for either replay.

**Obra derivada de MBAR24 2024 CC-BY-NC 4.0 ihm.es**

© Instituto Hidrográfico de la Marina. [Noncommercial use only](https://ideihm.covam.es/documentos/LICENCIA_GENERICA_MBAR24_CDIHM.pdf). Unsuitable for navigation. The IHM has no role in the simulation. The [nautical chart](../../../vdes/coruna/images/README.md) has its own terms.

## Reading the files

- `manifest.json` records the source checksum, zero-based window, local coordinates and vertical datum. The origin of the coordinate system is the published position of [IEO station E4CO](https://www.seriestemporales-ieo.net/documentos/mapas/tabla_radiales-ieo.pdf), 43.363° N, 8.370° W. The manifest’s `originX` and `originY` locate the centre of the first cell relative to E4CO.
- `depth.csv` contains 217 columns eastward and 201 rows southward. The 38,985 submerged cells give positive depths in metres. The 291 cells at or above the vertical zero use the grid format’s `land` marker. The 4,341 missing values use `-9999`. The replay shades both categories grey. It never fills gaps with invented depths.
- `temperature.csv` supplies five fictional samples in degrees Celsius at times in nanoseconds since the start of the simulation. The single-station replay covers the first 495 seconds of the [arrival scenario](../../../vdes/coruna/arrival.csv).
- `e4co.csv` and `epco.csv` supply seven fictional pairs for the 900-second comparison. EPCO uses the published coordinates 43.364° N, 8.386° W. IEO lists a depth of 5 m there and the nearest grid value is 9.52 m. Neither site is a confirmed acoustic installation.
- `breakwater.xml` defines a solid centred 12 m below the model surface, 30 m across and 32 m tall. Its centreline runs from an approximate point on the chart (43.36910° N, 8.38528° W) to the breakwater light (43.36505° N, 8.374683° W). The dimensions are illustrative. The converter projects both ends to Earth-centred WGS84 and builds the vertices relative to the midpoint. The grid alone never attenuates a packet.

The GeoTIFF stores negative values underwater in its Depth band. The crop keeps the native point samples. Their 16 m spacing in World Mercator (EPSG:3395) corresponds to about 11.65 m on the ground at E4CO. The local grid uses the projection scale there throughout this small window. Comparing every cell centre to its inverse projection on the replay’s longitude and latitude axes gives a maximum difference below 0.14 m. This checks map alignment only. It gives no estimate of survey accuracy.

The model takes the IHM hydrographic reference surface (SRVH) as zero and ignores tides. At E4CO, the grid gives 20.639 m and the station list gives 22 m. Their spatial sampling and reference levels may differ. The grid constrains the displayed geometry. The acoustic receiver uses a direct path at a constant speed.

## Reproducing the extract

The included grid is enough to run and check the replay. To regenerate it, download the original 16 m GeoTIFF and run the following from the showcase directory with Python and Rasterio (tested with 1.5.2).

```sh
python3 prepare_depth.py --source ../../vdes/coruna/MBAR2024_16_ES400412_EPSG3395.tif --output regenerated
cmp data/manifest.json regenerated/manifest.json
cmp data/depth.csv regenerated/depth.csv
cmp data/breakwater.xml regenerated/breakwater.xml
```

The converter checks the edition and pixel registration before writing. Run `python3 replay.py --check` and `python3 collection.py --check` in the ARDORA environment to check both replays. The checks test the receiver track and every clear direct path against the grid. The no-wall control deliberately permits paths through the breakwater footprint.
