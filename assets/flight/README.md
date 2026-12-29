# Atlas naturel hors ligne

`atlas.bin` contient la texture Natural Earth II avec relief ombré et fonds
marins, redimensionnée à 2048 × 1024 et indexée sur 256 couleurs RGB565.
Un masque flou accentue le relief avant la réduction de palette. Le bleu des grandes profondeurs est assombri pour distinguer les plateaux côtiers.
Elle pèse 792 896 octets, dont un en-tête versionné et une somme CRC32.
Chaque tuile de 8 × 8 pixels utilise quatre couleurs de la palette. Les côtes, les frontières terrestres et les 1 234 villes sont issues de Natural Earth 1:50m. Le globe projette les lignes à chaque changement de vue. Les villes sont classées par population et les libellés qui se chevauchent sont écartés.
Elle est chargée en PSRAM au démarrage ; le zoom ne lit aucun fichier.

Source : [Natural Earth II 1:50m](https://www.naturalearthdata.com/downloads/50m-raster-data/50m-natural-earth-2/).
Données cartographiques dans le [domaine public](https://www.naturalearthdata.com/about/terms-of-use/),
indépendamment de la licence du firmware. Aucun compte ni abonnement requis.

Archive de référence :
`https://naturalearth.s3.amazonaws.com/50m_raster/NE2_50M_SR_W.zip`
SHA-256 : `7e0e07089b699a3cccad98dd1b2446390d8e3f8c5006359d477a329cebcafaa9`.

Pour régénérer la texture avec Python et Pillow :

```sh
python tools/generate_flight_atlas.py /PATH/NE2_50M_SR_W.tif
# Dans le dossier source, placer les trois GeoJSON avant de lancer cette commande.
python tools/add_flight_detail.py /PATH/geojson
```

Après installation du firmware qui gère l’atlas :

```sh
python tools/install_flight_atlas.py http://LOCAL-DEVICE-IP
```

Redémarrer ensuite le module depuis le panneau local. L’installation écrit
uniquement `/flight-atlas.bin`, après validation complète, par remplacement
atomique. Une texture absente, corrompue ou impossible à charger laisse le globe
vectoriel existant disponible. Les mises à jour OTA conservent ce fichier ; ne
pas reflasher tout le système de fichiers pour installer cet atlas.

`/api/flight` expose `atlasReady` et le temps de calcul du dernier aperçu dans
`globePreviewBuildUs` (surface seule, pas une mesure de latence tactile totale).

Les trois fichiers de [Natural Earth](https://github.com/nvkelso/natural-earth-vector/tree/master/geojson) sont `ne_50m_coastline.geojson`, `ne_50m_admin_0_boundary_lines_land.geojson` et `ne_50m_populated_places_simple.geojson`. Le firmware lit aussi les anciens atlas MRATLAS1 et MRATLAS2.

## Relief au zoom

La couche facultative de 2688 × 1344 échantillons encode les détails du relief de Natural Earth II. Elle se superpose progressivement au-delà du zoom ×2. Pour la générer puis la charger après installation du firmware compatible, exécuter les commandes suivantes et redémarrer le radar.

```sh
python tools/generate_flight_relief.py /PATH/NE2_50M_SR_W.tif
python tools/install_flight_atlas.py http://LOCAL-DEVICE-IP --atlas assets/flight/relief.bin
```
