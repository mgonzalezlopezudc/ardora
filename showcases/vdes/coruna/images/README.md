# A Coruña inner port chart

© Instituto Hidrográfico de la Marina. **Noncommercial use only. Unsuitable
for navigation.** The [IHM reuse terms](https://ideihm.covam.es/portal/licencias/)
apply to the chart, including the copies in the replay, video and Qtenv captures.
The institute has no role in the simulation. The vessel, messages, route
and radio station are fictional.

`coruna-enc.png` is the unmodified response to this
[WMS GetMap request](https://ideihm.covam.es/encwms/wms?SERVICE=WMS&VERSION=1.3.0&REQUEST=GetMap&LAYERS=ENC&STYLES=&CRS=EPSG:4326&BBOX=43.354,-8.405,43.375,-8.362&WIDTH=2048&HEIGHT=1375&FORMAT=image/png)
from the [IHM electronic chart service](https://ideihm.covam.es/portal/servicios-web/).
Retrieval date was 25 December 2026. The service may change the chart.
The saved PNG has SHA-256 digest
`3d02e83c26174db14dc3ea11ca8e5deaf0321098d272f61a6dc86103699936fc`.

WMS 1.3.0 takes the EPSG:4326 bounds in latitude, longitude order. The
northwest corner is 43.375° N, 8.405° W. The southeast corner is
43.354° N, 8.362° W. Both views use linear longitude and latitude axes.
As a registration check, [IHM light 03590](https://ideihm.covam.es/wfs/lucesIHM?service=WFS&version=1.0.0&request=GetFeature&typename=LUCES&bbox=-8.405,43.354,-8.362,43.375)
at the breakwater tip (43.365050° N, 8.374683° W) projects to about
(1444, 651) pixels from the top left of the 2048 × 1375 raster.
