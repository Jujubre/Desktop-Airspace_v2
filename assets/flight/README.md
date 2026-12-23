# Atlas naturel hors ligne

`atlas.bin` contient la texture Natural Earth II avec relief ombré et fonds
marins, redimensionnée à 1024 × 512 et indexée sur 256 couleurs RGB565.
Elle pèse 524 816 octets, dont un en-tête versionné et une somme CRC32.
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
