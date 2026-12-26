# Field data for Four places at sea

Which parts of the map affect the simulation? Only the positions, detection
times and signed depth sample listed below enter the comparisons. The
photographs and relief have no effect on radio propagation. Use the
checked-in extracts for offline playback and simulation. The maps are
unsuitable for navigation.

## Monterey Canyon

E. Lundsten (2019), MBARI, [Coordinated Canyon Experiment data report](https://www.mbari.org/data/coordinated-canyon-experiment-cce-data-report/). The [event table](https://data.mbari.org/activities/cce/MBCCE_EventTiming.xlsx) gives the times at which instruments sensed a flow. Subtract the MS1 time from the MS2 time on each date. Join the deployment IDs to the [station workbook](https://data.mbari.org/activities/cce/MBCCE_DataReportFiles-WEB.xlsx) using the acoustic Doppler current profiler rows 65 m above the bottom. Retain the listed times without estimating a correction for instrument drift. The [flow archive](https://www.marine-geo.org/tools/search/Files.php?data_set_uid=24529) documents the movement of MS1 in January.

| Date in 2016 | Deployment IDs | First detection | Second detection | Interval |
| --- | --- | --- | --- | --- |
| 15 January | MS1_20151006, MS2_20151005 | 21:43:25 | 22:08:57 | 1532 s |
| 1 September | MS1_20160404, MS2_20160407 | 01:29:24 | 02:07:21 | 2277 s |

P. Dartnell, A. C. Ritchie, D. P. Finlayson and R. G. Kvitek (2015), [BathymetryB, Monterey Canyon and Vicinity](https://cmgds.marine.usgs.gov/data/csmp/MontereyCanyon/data_catalog_MontereyCanyon.html), USGS Data Series 781. Credit to the U.S. Geological Survey, California State University Monterey Bay Seafloor Mapping Lab and MBARI. See the [original metadata](https://cmgds.marine.usgs.gov/data/csmp/MontereyCanyon/metadata/BathymetryB_5m_MontereyCanyon_metadata.html). The source is public-domain USGS data. The extract covers eastings 596300–604800 m and northings 4070370–4074450 m in NAD83 / UTM zone 10N (EPSG:26910), at 5 m spacing. Heights use NAVD 88. Treat the logged geographic positions as WGS 84. The simulated relay at 36.7908° N, 121.874° W is 100 m below the model surface. Its projected position is 48.973% across and 53.755% down the image.

## San Francisco Bay

USCG Navigation Center, BOEM and NOAA Office for Coastal Management, [Nationwide Automatic Identification System 2023](https://www.fisheries.noaa.gov/inport/item/70162). The [15 June CSV](https://noaaocm.blob.core.windows.net/ais/csv2/csv2023/ais-2023-06-15.csv.zst) is filtered to roughly one-minute reports. Keep the 03:38–04:08 UTC excerpt, sort by timestamp and interpolate only the two boundary points in latitude and longitude. Each track contains 28 recorded positions and two endpoints at zero model altitude. The simulator follows the timed geographic legs. The browser linearly interpolates the short legs for display.

| File | Source vessel name | Simulation label |
| --- | --- | --- |
| ship.csv | MSC TERESA | Inbound |
| ferry.csv | CETUS | Ferry A |
| second.csv | HYDRUS | Ferry B |

Each station uses a fictional identity. No archived message or timing is treated as evidence of modeled reception. The two texts are invented. The chosen coastal station is illustrative.

## Heron Reef and the two satellite images

Australian Institute of Marine Science, [Heron Island Automated Marine Weather and Oceanographic Station](https://portal.aodn.org.au/details/aefce70d-0ca2-494a-a8f9-47499e2c7f6e). The floats, poles and island base inspired the question. The four acoustic nodes, 25.4 °C test value and crash are fictional. The map places the island receiver just offshore at 23.44245° S, 151.9195° E. East and north use a local approximation of 102200 and 110750 metres per degree respectively. The simulation computes ranges from the local Cartesian positions in reef.ini.

Contains modified [Copernicus Sentinel data](https://dataspace.copernicus.eu/data-collections/copernicus-sentinel-missions/sentinel-2) 2025 and 2026. Sentinel-2 L2A true-colour composites from the [Earth Search archive](https://earth-search.aws.element84.com/v1/collections/sentinel-2-l2a) are cropped, reprojected to longitude and latitude, bilinearly resampled and encoded as 1200 × 800 JPEGs. Golden Gate uses S2B_10SEG_20251229_0_L2A. Heron Reef uses S2B_56KLV_20260811_0_L2A. The array order in sites.json is west, south, east, north.

## Axial Seamount

[NSF Ocean Observatories Initiative](https://oceanobservatories.org/site/rs03ccal/), Central Caldera RS03CCAL-MJ03F-05-BOTPTA301. The replay shows 271 one-minute BOTSFLU-MEANDEPTH values in metres on 24 April 2015. The transmitted point at 07:30 UTC is −1510.0463867188 m, rounded to −1510.046 m. This is the signed mean seafloor depth product. The separate raw bottom pressure field was missing for that sample. The series alone does not measure magma volume. [NOAA describes the eruption records](https://www.pmel.noaa.gov/eoi/rsn/24April2015_event.html). The actual system used a cable.

Relief derived from Ryan et al. (2009), [Global Multi-Resolution Topography Synthesis](https://doi.org/10.1029/2008GC002332), [GMRT data](https://doi.org/10.1594/IEDA.100001), [CC BY 4.0](https://www.gmrt.org/about/terms_of_use.php). The GridServer response was 293 × 343 cells in EPSG:4326, approximately 43 m apart at the caldera. Use the returned bounds in sites.json. The gridded seabed is independent of the instrument depth. It does not reconstruct the summit on the day of the eruption.

Both relief images use slope shading. Their PNG companions encode depth rounded to whole metres as red + 256 × green, with 65535 for missing cells. Grey areas have no depth. The simulation uses unrounded geographic inputs from the configuration.

The NED editor and Qtenv share PNG copies of the canyon, reef and caldera maps in `images/maps/field` at the ARDORA root. The preparation script converts the replay JPEGs to these display images. The PNGs here in `data` are numeric depth grids for the replay.

## Regenerate the extracts

The simulation runner requires only Python's standard library. The optional preparation step needs internet access and several hundred megabytes of temporary space. From showcases/field, run the following in Bash. The script reads only the needed windows from the Sentinel cloud-optimised GeoTIFFs. The upstream GMRT synthesis and source archives can change.

```bash
set -e
raw=$(mktemp -d)
for name in MBCCE_EventTiming.xlsx MBCCE_DataReportFiles-WEB.xlsx; do
    curl -fsSL "https://data.mbari.org/activities/cce/$name" -o "$raw/$name"
done
grid=BathymetryB_5m_MontereyCanyon.zip
curl -fsSL "https://cmgds.marine.usgs.gov/data/csmp/MontereyCanyon/data/$grid" -o "$raw/$grid"
ais=ais-2023-06-15.csv.zst
curl -fsSL "https://noaaocm.blob.core.windows.net/ais/csv2/csv2023/$ais" -o "$raw/$ais"
curl -fsSL 'https://www.gmrt.org/services/GridServer?minlongitude=-130.09&maxlongitude=-129.93&minlatitude=45.89&maxlatitude=46.02&format=geotiff&resolution=max&layer=topo' -o "$raw/axial.tif"
curl -fsSL 'https://erddap.dataexplorer.oceanobservatories.org/erddap/tabledap/ooi-rs03ccal-mj03f-05-botpta301.csv?time,latitude,longitude,z,botpres,botpres_qc_agg,botsflu_meandepth&time%3E=2015-04-24T05:30:00Z&time%3C=2015-04-24T10:00:00Z' -o "$raw/pressure.csv"
uv run --with numpy,scipy,openpyxl,pyproj,rasterio,pillow,zstandard python prepare.py "$raw"
python3 replay.py --check
```

All sources were retrieved on 25 December 2026. Check a fresh download against the original SHA-256 values with `(cd "$raw" && sha256sum -c -) < data/sources.sha256`. Changes in the rendering libraries can also affect the image bytes.
