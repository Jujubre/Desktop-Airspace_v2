R"HTML(
<!doctype html><html lang="fr"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><meta name="referrer" content="no-referrer"><title>Desktop Airspace · Configuration</title><style>
:root{font-family:system-ui,-apple-system,Segoe UI,sans-serif;color:#dce8e5;background:#0b1318;color-scheme:dark;line-height:1.5}*{box-sizing:border-box}body{margin:0}main{max-width:1060px;margin:auto;padding:24px 20px 100px}header{display:flex;align-items:center;justify-content:space-between;gap:16px;margin-bottom:24px}.brand{font-size:20px;font-weight:800;letter-spacing:-.5px;color:#f5faf8}.tag{font-size:12px;border:1px solid #36534c;padding:5px 10px;border-radius:30px;color:#a5c2b7}h1{font-size:30px;line-height:1.2;letter-spacing:-.8px;margin:8px 0 12px;color:#f4faf7}h2{font-size:19px;line-height:1.35;margin:0 0 12px;color:#f4faf7}p{margin:6px 0;color:#a7bbb5}a{color:#73dfba;text-underline-offset:3px}:focus-visible{outline:3px solid #8ff7d3;outline-offset:3px}.eyebrow{font-size:11px;font-weight:800;letter-spacing:1.6px;color:#78bba4;margin-bottom:8px}.tabs{display:grid;grid-template-columns:repeat(7,1fr);gap:5px;padding:7px;background:#111f25;border:1px solid #284038;border-radius:14px;margin:0 0 30px}.tab{background:transparent;color:#b0c5be;border-radius:9px;margin:0;padding:10px 6px;font-size:13px;min-height:48px}.tab.active{background:#244f41;color:#caffea}.page{display:none}.page.active{display:block}.page-heading{margin:28px 0}.page>section,.overview-grid>section{background:#121f25;border:1px solid #2b403b;border-radius:16px;padding:24px;margin:16px 0}.overview-grid{display:grid;grid-template-columns:1fr 1fr;gap:16px}.overview-grid>section{margin:0}.stack{display:grid;gap:14px}.row{display:grid;gap:7px}.toggle{display:flex;justify-content:flex-start;align-items:center;gap:12px;min-height:44px;font-weight:500}label{display:flex;justify-content:space-between;gap:10px;font-size:14px;font-weight:650;color:#d3e2dc}input,select{width:100%;min-height:46px;border:1px solid #40594f;border-radius:9px;background:#0c171c;color:#f1f8f4;padding:10px 12px;font:inherit}input[type=checkbox]{width:21px;min-height:21px;flex-shrink:0;accent-color:#63d7ad}input[type=range]{accent-color:#63d7ad}input[type=color]{height:46px;padding:4px}button{font:inherit;font-size:14px;min-height:46px;border:1px solid transparent;border-radius:9px;background:#a2ebc8;color:#103326;font-weight:750;padding:11px 18px;cursor:pointer;width:fit-content;max-width:100%}button.secondary{background:#20382f;color:#d1efdf;border-color:#3c594b}button.danger{background:#713b38;color:#fff}button:disabled{opacity:.45;cursor:not-allowed}output{color:#a2ebc8;font-variant-numeric:tabular-nums}fieldset{border:0;margin:0;padding:0;min-width:0}fieldset:disabled{opacity:.45}details{border-top:1px solid #2b4238;padding-top:14px}summary{cursor:pointer;color:#c9e5d8;font-weight:650;min-height:36px}details .stack{margin-top:14px}.hint{font-size:13px;color:#9cb4a9;line-height:1.6}.notice{border:1px solid #365748;background:#18372c;color:#c5e7d7;padding:12px 14px;border-radius:9px;font-size:14px}.statusline{font-size:14px;color:#b2edcc;min-height:22px}.feedback{position:fixed;bottom:0;left:0;right:0;margin:0;padding:12px max(20px,calc((100vw - 1020px)/2));background:#13271f;border-top:1px solid #395d49;z-index:5;min-height:46px;color:#caffde}.feedback:empty{display:none}.retry-actions{position:fixed;right:14px;bottom:68px;z-index:6;max-width:calc(100vw - 28px)}dl{display:grid;grid-template-columns:1fr 1fr;gap:10px;margin:0}dt{color:#a5bfb0}dd{margin:0;text-align:right;overflow-wrap:anywhere}ol{padding-left:24px;margin:0}li{margin:8px 0}footer{margin-top:32px}body.wizard main{max-width:640px}
#wizardTitle:focus,#wifiHandoff:focus{outline:none}
body.wizard #wifiSettings .row.manual-ssid{display:none}
body.wizard #wifiSettings .stack{gap:16px}
body.wizard #wifiSettings button.secondary{justify-self:start;background:none;border:0;min-height:36px;width:auto;padding:0;color:#a2ebc8}
body.wizard .tabs,body.wizard .page-heading,body.wizard .page>section,body.wizard .overview-grid,body.wizard .wizard-current>h2,body.wizard #connectionBadge,body.wizard footer,body.wizard #wifiSettings .stack>p,body.wizard #locationSettings .stack>p:first-child,body.wizard #locationStatus{display:none}
body.wizard .page{display:contents}
body.wizard .page>section.wizard-current{display:block;background:none;border:0;margin:22px 0 0;padding:0}
#wizardReview{display:none}
body.wizard #wizardReview.wizard-current{display:block}
.wizard-footer{display:flex;align-items:center;flex-wrap:wrap;gap:10px;margin-top:18px}
.wizard-footer p{flex-basis:100%;font-size:14px}
#wizardPause{display:block;margin:12px auto;background:none;color:#acc6bb;font-weight:500}
#wifiHandoff:not([hidden])~*{display:none}
#wifiHandoff{margin-top:10vh;overflow-wrap:anywhere}
#wifiHandoff .notice{margin:22px 0;font-size:17px}
#wifiHandoff button,#radarLink{width:100%;margin-top:14px}
#wifiHandoff strong,#homeAddress{color:#a2ebc8}#homeAddress{display:block;padding:12px 0;font-weight:700;user-select:text;-webkit-user-select:text}
#radarLink{display:block;padding:12px;text-align:center;background:#a2ebc8;color:#103326;border-radius:9px;font-weight:700}
[hidden]{display:none!important}@media(max-width:720px){main{padding:18px 14px 90px}.tabs{grid-template-columns:repeat(4,1fr);gap:4px;margin-bottom:22px}.tab{font-size:12px;padding:8px 3px}.page>section,.overview-grid>section{padding:19px 16px;border-radius:13px}.overview-grid{grid-template-columns:1fr;gap:12px}h1{font-size:27px}button{width:100%}.tabs button{width:auto}header{margin-bottom:18px}.wizard-footer button{flex:1;min-width:100px}.wizard-footer button.secondary{font-size:13px}dl{font-size:14px}.tag{font-size:11px}}
</style></head><body><main><header><div class="brand">Desktop Airspace</div><span class="tag" id="connectionBadge">Connexion au radar…</span></header><nav class="tabs" aria-label="Rubriques de configuration"><button type="button" class="tab" data-page="home" onclick="showTab('home')" aria-current="false">Accueil</button><button type="button" class="tab" data-page="network" onclick="showTab('network')" aria-current="false">Connexion</button><button type="button" class="tab" data-page="radar" onclick="showTab('radar')" aria-current="false">Radar</button><button type="button" class="tab" data-page="maps" onclick="showTab('maps')" aria-current="false">Cartes</button><button type="button" class="tab" data-page="flight" onclick="showTab('flight')" aria-current="false">Suivi de vol</button><button type="button" class="tab" data-page="display" onclick="showTab('display')" aria-current="false">Affichage</button><button type="button" class="tab" data-page="device" onclick="showTab('device')" aria-current="false">Appareil</button></nav><div id="wifiHandoff" hidden tabindex="-1" aria-labelledby="handoffTitle">
<p class="eyebrow">CONNEXION DU RADAR</p>
<h1 id="handoffTitle">Le radar va changer de réseau</h1>
<p>Wi-Fi de la maison · <strong id="homeNetwork"></strong></p>
<div class="notice" role="status"><p id="handoffHint"></p>
<a id="homeAddress" target="_blank" rel="noopener noreferrer" hidden></a><a id="radarLink" hidden>Continuer la configuration</a></div>
<p id="qrHelp"></p>
<button id="confirmWifi" type="button" onclick="saveWifi(true)">Enregistrer et connecter</button>
<button type="button" class="secondary" onclick="returnToWifi()" id="editWifi">Modifier le réseau</button>
</div>
<div id="wizardPanel" hidden><h1 id="wizardTitle" tabindex="-1"></h1><p id="wizardDescription"></p></div><form id="cfgForm" onsubmit="event.preventDefault()"><div id="home" class="page"><div class="page-heading"><p class="eyebrow">CONFIGURATION</p><h1>Bienvenue à bord</h1><p>Un espace pour chaque fonction. Vos réglages enregistrés sont conservés.</p></div><section id="welcomeSettings"><h2>Votre radar, à votre rythme</h2><div class="stack"><p>Commencez par la connexion et le lieu, puis activez les fonctions qui vous intéressent. Vous pourrez toujours revenir sur vos choix.</p><button type="button" onclick="startWizard()">Ouvrir l’assistant de configuration</button><p id="setupSummary" class="hint"></p></div></section><div class="overview-grid"><section><p class="eyebrow">CONNEXION</p><h2 id="overviewWifi">Chargement…</h2><p id="overviewLocation">Vérification du lieu…</p><button type="button" class="secondary" onclick="showTab('network')">Connexion et lieu</button></section><section><p class="eyebrow">CARTE DU RADAR</p><h2 id="overviewMap">Chargement…</h2><p>Un fond de carte pour les avions autour de vous.</p><button type="button" class="secondary" onclick="showTab('maps')">Configurer la carte</button></section><section><p class="eyebrow">SUIVI DE VOL</p><h2 id="overviewFlight">Chargement…</h2><p id="overviewFlightDetail">Une clé Airframes, puis le vol à suivre.</p><button type="button" class="secondary" onclick="showTab('flight')">Configurer le suivi</button></section><section><p class="eyebrow">AFFICHAGE</p><h2 id="overviewDisplay">Chargement…</h2><p>Luminosité, texte, couleurs et symboles.</p><button type="button" class="secondary" onclick="showTab('display')">Personnaliser l’écran</button></section></div><section id="wizardReview"><h2>Votre configuration est prête</h2><div class="stack"><p id="wizardSummary"></p><p>Les étapes facultatives restent accessibles depuis les rubriques Cartes et Suivi de vol.</p></div></section></div><div id="network" class="page"><div class="page-heading"><p class="eyebrow">CONFIGURATION</p><h1>Connexion et lieu</h1><p>Les deux bases pour un radar bien configuré.</p></div><section id="wifiSettings"><h2>Connecter le radar au Wi-Fi</h2><div class="stack"><p>Choisissez votre réseau <strong>2,4 GHz</strong>. Votre téléphone et le radar doivent utiliser le même réseau pour ouvrir cette page.</p><p id="wifiSetupStatus" class="notice">Vérification de la connexion…</p><div class="row"><label for="ssidSelect">Réseaux disponibles</label><select id="ssidSelect" data-nosave="1" onchange="selectWifiNetwork()"><option value="">Lancez une recherche pour choisir</option></select></div><button type="button" class="secondary" onclick="scanWifi()">Rechercher les réseaux</button><div class="row"><label for="ssid">Nom du réseau Wi-Fi</label><input id="ssid" name="ssid" autocomplete="off" placeholder="Nom de votre Wi-Fi"></div>
<div class="row"><label for="password">Mot de passe du Wi-Fi</label><input id="password" name="password" type="password" placeholder="Laissez vide pour conserver le mot de passe"></div><label class="toggle"><input id="wifiOpenNetwork" type="checkbox" data-nosave="1"> Ce réseau n’a pas de mot de passe</label><button type="button" id="wifiNext" onclick="saveWifi()">Enregistrer et connecter</button><p class="hint">Sur le réseau déjà enregistré, laissez le mot de passe vide pour le conserver. Après connexion, le point d’accès se ferme : reconnectez le téléphone à votre Wi-Fi et utilisez l’adresse affichée sur le radar pour reprendre l’assistant.</p></div></section><section id="locationSettings"><h2>Placer le radar sur la carte</h2><div class="stack"><p>Le radar recherche les avions autour de ce point. Choisissez l’emplacement où il sera installé.</p><label for="locationLabel">Nom du lieu (facultatif)</label><input id="locationLabel" name="name" data-nosave="1" placeholder="Maison, bureau…"><button type="button" class="secondary" onclick="usePhoneLocation()">Partager ma position</button>
<p id="locationHelp" class="hint" role="status">Près du radar ? Une page sécurisée s’ouvrira pour demander votre position. Vous pourrez la vérifier avant de l’enregistrer.</p>
<div id="locationPaste" hidden><label for="coordinates">Coordonnées copiées depuis la carte</label>
<textarea id="coordinates" rows="2" style="width:100%;font:inherit" autocomplete="off" data-nosave="1" placeholder="48.8566, 2.3522" oninput="fillCoordinates()"></textarea></div><div class="row"><label for="lat">Latitude</label><input id="lat" name="lat" type="text" inputmode="text" pattern="^-?[0-9]+(\.[0-9]+)?$" placeholder="-90 to 90" required></div>
<div class="row"><label for="lon">Longitude</label><input id="lon" name="lon" type="text" inputmode="text" pattern="^-?[0-9]+(\.[0-9]+)?$" placeholder="-180 to 180" required></div>
<div class="row"><label for="timezone">Fuseau horaire</label><input id="timezone" name="timezone" value="Asia/Jerusalem"></div><button type="button" class="secondary" onclick="usePhoneTimezone()">Utiliser le fuseau du téléphone</button><p class="hint">Exemples : Europe/Paris, America/Toronto. Les coordonnées restent modifiables manuellement.</p><button type="button" onclick="applyLocation()">Enregistrer cet emplacement</button><p id="locationStatus" class="notice"></p></div></section></div><div id="radar" class="page"><div class="page-heading"><p class="eyebrow">CONFIGURATION</p><h1>Radar local</h1><p>Choisissez ce que vous souhaitez voir autour du radar.</p><p class="hint">Les changements de cette rubrique sont enregistrés automatiquement.</p></div><section id="radarSettings"><h2>Les avions autour de vous</h2><div class="stack"><div class="row"><label for="rangeNm">Portée (NM)</label><input id="rangeNm" name="rangeNm" type="number" min="5" max="320" step="5"></div>
<div class="row"><label for="units">Unités</label><select id="units" name="units"><option value="nm">Nautiques</option><option value="metric">Métriques</option></select></div>
<label class="toggle"><input type="checkbox" id="showGroundAircraft" name="showGroundAircraft" value="1"> Afficher les avions au sol</label>
<div class="row"><label for="highlightCallsign">Mettre un avion en évidence (indicatif, code ou immatriculation)</label><input id="highlightCallsign" name="highlightCallsign" type="text" maxlength="10" placeholder="e.g. ACA123 or C-FABC" autocomplete="off" spellcheck="false"></div><p class="hint">La portée est exprimée en milles nautiques (NM). Une portée plus grande couvre une zone plus large.</p></div></section><section id="providerSettings"><h2>Source des positions locales</h2><div class="stack"><div class="row"><label for="providerMode">Source des données</label><select id="providerMode" name="providerMode"><option value="auto">Automatique</option><option value="adsb_lol">ADSB.lol</option><option value="adsb_fi">ADSB.fi</option><option value="airplanes_live">Airplanes.live</option><option value="opensky">OpenSky</option></select></div><p class="hint">Laissez « Automatique » pour commencer. Cette source concerne les avions autour de vous ; Airframes est utilisé séparément pour suivre un vol.</p></div></section><section id="radarAdvanced"><h2>Repères et mouvement</h2><div class="stack"><details><summary>Ajuster les repères du radar</summary><div class="stack"><label class="toggle"><input type="checkbox" id="airportsEnabled" name="airportsEnabled" value="1"> Afficher les aéroports</label>
<label class="toggle"><input type="checkbox" id="airportLabelsEnabled" name="airportLabelsEnabled" value="1"> Afficher les codes des aéroports</label>
<label class="toggle"><input type="checkbox" id="rangeRingsEnabled" name="rangeRingsEnabled" value="1"> Cercles de distance</label>
<label class="toggle"><input type="checkbox" id="scopeEdgeEnabled" name="scopeEdgeEnabled" value="1"> Bord du radar</label>
<label class="toggle"><input type="checkbox" id="cardinalLabelsEnabled" name="cardinalLabelsEnabled" value="1"> Points cardinaux N/E/S/O</label>
<label class="toggle"><input type="checkbox" id="ordinalLabelsEnabled" name="ordinalLabelsEnabled" value="1"> Points intermédiaires NE/SE/NO/SO</label>
<label class="toggle"><input type="checkbox" id="rangeRingLabelsEnabled" name="rangeRingLabelsEnabled" value="1"> Distances sur les cercles</label>
<label class="toggle"><input type="checkbox" id="crosshairEnabled" name="crosshairEnabled" value="1"> Repère central</label>
<label class="toggle"><input type="checkbox" id="trailsEnabled" name="trailsEnabled" value="1"> Traînées des avions</label>
<label class="toggle"><input type="checkbox" id="sweepLineEnabled" name="sweepLineEnabled" value="1"> Ligne de balayage</label>
<div class="row"><label for="sweepSecondsPerRotation">Durée d’un tour de balayage (secondes) <output id="sweepSecondsPerRotationValue" for="sweepSecondsPerRotation"></output></label><input id="sweepSecondsPerRotation" name="sweepSecondsPerRotation" type="range" min="1" max="10" step="1"></div>
<div class="row"><label for="rangeRingStyle">Style des cercles de distance</label><select id="rangeRingStyle" name="rangeRingStyle"><option value="0">Continu</option><option value="1">Pointillé</option></select></div>
<div class="row"><label for="rangeRingThickness">Épaisseur des cercles de distance <output id="rangeRingThicknessValue" for="rangeRingThickness"></output></label><input id="rangeRingThickness" name="rangeRingThickness" type="range" min="1" max="5"></div>
<div class="row"><label for="scopeEdgeThickness">Épaisseur du bord du radar <output id="scopeEdgeThicknessValue" for="scopeEdgeThickness"></output></label><input id="scopeEdgeThickness" name="scopeEdgeThickness" type="range" min="1" max="5"></div>
<div class="row"><label for="crosshairStyle">Style du repère central</label><select id="crosshairStyle" name="crosshairStyle"><option value="0">Continu</option><option value="1">Pointillé</option></select></div>
<div class="row"><label for="crosshairThickness">Épaisseur du repère central <output id="crosshairThicknessValue" for="crosshairThickness"></output></label><input id="crosshairThickness" name="crosshairThickness" type="range" min="1" max="5"></div>
<div class="row"><label for="sweepFadeWidthDeg">Largeur du dégradé de balayage <output id="sweepFadeWidthDegValue" for="sweepFadeWidthDeg"></output></label><input id="sweepFadeWidthDeg" name="sweepFadeWidthDeg" type="range" min="8" max="90"></div>
<div class="row"><label for="airportIconType">Symbole des aéroports</label><select id="airportIconType" name="airportIconType"><option value="1">Point</option><option value="0">Piste dans un cercle</option><option value="2">Pistes</option></select></div></div></details></div></section></div><div id="maps" class="page"><div class="page-heading"><p class="eyebrow">CONFIGURATION</p><h1>Cartes</h1><p>Activez le service, puis choisissez l’apparence de la carte.</p></div><section id="mapKeySettings"><h2>1. Activer le fond de carte (facultatif)</h2><div class="stack"><p>La clé <strong>Geoapify</strong> sert au fond de carte du radar local. Elle est différente de la clé Airframes. Vous pouvez commencer sans fond de carte.</p><p id="mapKeyStatus" class="notice">Chargement de l’accès…</p><details><summary>Créer ma clé Geoapify, pas à pas</summary><div class="stack"><ol><li>Ouvrez <a href="https://myprojects.geoapify.com/" target="_blank" rel="noopener noreferrer">Geoapify My Projects ↗</a> et connectez-vous ou créez un compte.</li><li>Choisissez <strong>Create project</strong> et nommez le projet <strong>AirspaceESP32</strong>.</li><li>Ouvrez l’onglet <strong>API keys</strong>. Une première clé est créée automatiquement.</li><li>Copiez cette clé et revenez la coller ci-dessous.</li><li>Appuyez sur <strong>Enregistrer la clé de carte</strong>. La rubrique Appareil indique ensuite l’état du chargement.</li></ol><p class="hint">Un compte gratuit suffit pour commencer. <a href="https://www.geoapify.com/get-started-with-maps-api/" target="_blank" rel="noopener noreferrer">Guide officiel Geoapify ↗</a></p></div></details><div class="row"><label for="geoapifyApiKey">Votre clé Geoapify</label><input id="geoapifyApiKey" name="geoapifyApiKey" type="password" autocomplete="new-password" data-nosave="1" placeholder="Collez la clé copiée sur Geoapify"></div><button type="button" onclick="saveMapKey()">Enregistrer la clé de carte</button><p class="hint">Laissez vide pour conserver la clé existante. Une carte déjà en mémoire reste disponible hors connexion.</p><details><summary>Retirer la clé de carte</summary><div class="stack"><label class="toggle"><input type="checkbox" id="clearGeoapifyApiKey" name="clearGeoapifyApiKey" value="1" data-nosave="1"> Retirer la clé Geoapify enregistrée</label><p class="hint">Cochez puis utilisez le bouton d’enregistrement ci-dessus.</p></div></details></div></section><section id="mapStyleSettings"><h2>2. Choisir le fond de carte</h2><div class="stack"><p id="mapPrerequisite" class="hint"></p><fieldset id="mapStyleFields" class="stack"><div class="row"><label for="mapStyle">Style de carte</label><select id="mapStyle" name="mapStyle"><option value="dark_matter">Dark Matter</option><option value="osm_bright_grey">Light Grey</option><option value="osm_bright">OSM Bright</option><option value="positron">Positron</option></select></div>
<div class="row"><label for="mapBrightness">Luminosité de la carte <output id="mapBrightnessValue" for="mapBrightness"></output></label><input id="mapBrightness" name="mapBrightness" type="range" min="0" max="100"></div></fieldset><p class="hint">Un changement de style télécharge un nouveau fond de carte.</p></div></section></div><div id="flight" class="page"><div class="page-heading"><p class="eyebrow">CONFIGURATION</p><h1>Suivi de vol</h1><p>Connectez Airframes avant de choisir un vol.</p></div><section id="airframesSettings"><h2>1. Connecter Airframes</h2><div class="stack"><p>Airframes fournit les positions du vol suivi. Une clé est un code personnel qui autorise le radar à consulter ce service.</p><p id="airframesKeyStatus" class="notice">Chargement de l’accès…</p><details><summary>Créer ma clé Airframes, pas à pas</summary><div class="stack"><ol><li>Ouvrez <a href="https://app.airframes.io/user/settings/api-keys" target="_blank" rel="noopener noreferrer">Airframes → Settings → API Keys ↗</a> et connectez-vous ou créez un compte.</li><li>Choisissez <strong>New Key</strong> et nommez-la <strong>AirspaceESP32</strong>.</li><li>Choisissez <strong>Full access</strong> : la recherche du radar nécessite actuellement ce droit, même pour lire les positions. <a href="https://docs.airframes.io/api/authentication/#choosing-a-scope" target="_blank" rel="noopener noreferrer">Explication officielle ↗</a></li><li>Appuyez sur <strong>Generate Key</strong>. Copiez la clé immédiatement : elle ne sera affichée qu’une fois.</li><li>Revenez ici, collez la clé et appuyez sur <strong>Enregistrer la clé Airframes</strong>.</li></ol><p class="hint">Utilisez une clé dédiée à ce radar. Le forfait gratuit convient à un seul radar à cette cadence.</p></div></details><label for="airframesApiKey">Votre clé Airframes</label><input id="airframesApiKey" type="password" maxlength="512" data-nosave="1" autocomplete="new-password" autocapitalize="none" spellcheck="false" placeholder="Collez la clé copiée sur Airframes"><button type="button" onclick="saveAirframesKey()">Enregistrer la clé Airframes</button><p class="hint">Une clé enregistrée reste masquée. Laissez vide pour la conserver. Les clés sont exclues des sauvegardes et du contrôle à distance.</p><details><summary>Remplacer ou retirer la clé</summary><div class="stack"><label class="toggle"><input id="clearAirframesApiKey" type="checkbox" data-nosave="1"> Retirer la clé enregistrée</label><p class="hint">Cochez puis utilisez le bouton d’enregistrement ci-dessus. Le suivi attendra une nouvelle clé.</p></div></details></div></section><section id="followSettings"><h2>2. Choisir le vol</h2><div class="stack"><p id="flightPrerequisite" class="notice">Enregistrez d’abord une clé Airframes, dans la section précédente.</p><fieldset id="flightFields" disabled class="stack"><label class="toggle"><input type="checkbox" id="followEnabled" data-nosave="1"> Activer le suivi d’un vol</label>
<div class="row"><label for="followName">Prénom du voyageur</label><input id="followName" data-nosave="1" maxlength="24" placeholder="Phil" autocomplete="off"></div>
<div class="row"><label for="followFlight">Numéro du vol</label><input id="followFlight" data-nosave="1" maxlength="8" placeholder="AC870" autocomplete="off" spellcheck="false"></div>
<div class="row"><label for="followDate">Jour de départ (UTC)</label><input id="followDate" data-nosave="1" type="date" min="2024-01-01" max="2099-12-31"></div><p class="hint">Exemple : AC870 est le numéro commercial. Choisissez le jour de départ en UTC ; il peut différer de la date locale autour de minuit.</p><details><summary>Indicatif radio (facultatif)</summary><div class="stack"><div class="row"><label for="followCallsign">Indicatif radio (facultatif)</label><input id="followCallsign" data-nosave="1" maxlength="8" placeholder="ACA870" autocomplete="off" spellcheck="false"></div><p class="hint">Laissez vide dans la plupart des cas. Exemple d’indicatif connu : ACA870.</p></div></details><label class="toggle"><input type="checkbox" id="followAutoSwitch" data-nosave="1"> Ouvrir le suivi automatiquement lorsque l’avion est identifié</label><button id="saveFollowButton" type="button" onclick="saveFollow()">Enregistrer le vol</button></fieldset><p id="followStatus" class="statusline"></p><details><summary>Comprendre le suivi</summary><div class="stack"><p>Les données Airframes sont consultées au plus toutes les trois minutes : 480 requêtes par 24 heures pour un radar. Les clés du même compte partagent le quota gratuit de 500 par jour.</p><p>La couverture peut manquer, notamment au-dessus des océans. Une position estimée reste signalée comme telle. Une arrivée confirmée termine le suivi et ramène l’écran au radar.</p><p>Sur l’écran : glissez à droite pour ouvrir le suivi, touchez pour changer de vue et glissez à gauche pour revenir. Les références de trajet proviennent d’ADSBDB.</p></div></details></div></section><section id="remoteSettings"><h2>Contrôle par Internet (avancé et facultatif)</h2><div class="stack"><p>Le contrôle local sur ce Wi-Fi fonctionne déjà. Le contrôle depuis Internet nécessite votre propre relais Cloudflare ; aucune clé Airframes n’y est envoyée.</p><p id="remoteStatus" class="statusline"></p><details><summary>Associer un relais déjà préparé</summary><div class="stack"><p class="hint">Le guide remote-control/README.md du projet explique comment préparer le relais et ses fichiers privés. Cette étape est destinée à la personne qui prépare le radar.</p><label for="remotePairing">Contenu du fichier device-pairing.json</label><input id="remotePairing" type="password" data-nosave="1" maxlength="512" autocomplete="off" placeholder="Paste device-pairing.json"><button type="button" onclick="pairRemote()">Associer ce radar</button><label for="remotePhoneLink">Lien de configuration pour le QR (facultatif)</label><input id="remotePhoneLink" type="password" data-nosave="1" maxlength="319" autocomplete="off" placeholder="Paste editorUrl from private-access.json"><button type="button" onclick="saveRemotePhoneLink()">Enregistrer le lien du QR</button><p class="hint">Copiez editorUrl depuis private-access.json. Toute personne qui scanne ce QR pourra modifier le vol suivi. Sans ce lien, le QR ouvre le panneau local.</p><button type="button" class="secondary" onclick="unpairRemote()">Déconnecter le relais</button></div></details></div></section></div><div id="display" class="page"><div class="page-heading"><p class="eyebrow">CONFIGURATION</p><h1>Affichage</h1><p>Les réglages essentiels d’abord. Les détails restent à portée de main.</p><p class="hint">Les changements de cette rubrique sont enregistrés automatiquement.</p></div><section id="displaySettings"><h2>Lisibilité de l’écran</h2><div class="stack"><div class="row"><label for="brightness">Luminosité <output id="brightnessValue" for="brightness"></output></label><input id="brightness" name="brightness" type="range" min="5" max="255"></div>
<input id="displayRotation" name="displayRotation" type="hidden" value="0">
<div class="row"><label>Orientation de l’écran</label><button type="button" class="secondary" onclick="rotateScreen()">Tourner de 90° · <span id="displayRotationLabel">0 deg</span></button></div>
<div class="row"><label for="aircraftLabelMode">Informations des avions</label><select id="aircraftLabelMode" name="aircraftLabelMode"><option value="basic">Indicatif + altitude/vitesse</option><option value="callsign">Indicatif uniquement</option><option value="full">Informations complètes</option><option value="off">Masquées</option></select></div></div></section><section id="sizingSettings"><h2>Taille du texte et des symboles</h2><div class="stack"><div class="row"><label for="aircraftIconScale">Taille des avions <output id="aircraftIconScaleValue" for="aircraftIconScale"></output></label><input id="aircraftIconScale" name="aircraftIconScale" type="range" min="70" max="160"></div>
<div class="row"><label for="aircraftTextScale">Taille du texte des avions <output id="aircraftTextScaleValue" for="aircraftTextScale"></output></label><input id="aircraftTextScale" name="aircraftTextScale" type="range" min="70" max="220"></div>
<div class="row"><label for="fontStyle">Police de caractères</label><select id="fontStyle" name="fontStyle"><option value="0">Radar Block</option><option value="1">Arial</option><option value="2">Console</option></select></div><details><summary>Espacements et détails</summary><div class="stack"><div class="row"><label for="aircraftLabelSpacing">Écart entre les étiquettes <output id="aircraftLabelSpacingValue" for="aircraftLabelSpacing"></output></label><input id="aircraftLabelSpacing" name="aircraftLabelSpacing" type="range" min="12" max="60"></div>
<div class="row"><label for="airportLabelScale">Taille du nom des aéroports <output id="airportLabelScaleValue" for="airportLabelScale"></output></label><input id="airportLabelScale" name="airportLabelScale" type="range" min="70" max="160"></div>
<div class="row"><label for="labelBackplateOpacity">Opacité du fond des étiquettes <output id="labelBackplateOpacityValue" for="labelBackplateOpacity"></output></label><input id="labelBackplateOpacity" name="labelBackplateOpacity" type="range" min="0" max="100"></div></div></details></div></section><section id="colorSettings"><h2>Personnaliser les couleurs</h2><div class="stack"><details><summary>Afficher la palette</summary><div class="stack"><div class="row"><label for="aircraftColor">Avions</label><input id="aircraftColor" name="aircraftColor" type="color"></div>
<div class="row"><label for="highlightColor">Avion mis en évidence</label><input id="highlightColor" name="highlightColor" type="color"></div>
<div class="row"><label for="sweepColor">Balayage</label><input id="sweepColor" name="sweepColor" type="color"></div>
<div class="row"><label for="trailColor">Traînées</label><input id="trailColor" name="trailColor" type="color"></div>
<div class="row"><label for="labelColor">Numéro des vols</label><input id="labelColor" name="labelColor" type="color"></div>
<div class="row"><label for="altitudeLabelColor">Altitude</label><input id="altitudeLabelColor" name="altitudeLabelColor" type="color"></div>
<div class="row"><label for="speedLabelColor">Vitesse</label><input id="speedLabelColor" name="speedLabelColor" type="color"></div>
<div class="row"><label for="detailBackgroundColor">Fond de la fiche avion</label><input id="detailBackgroundColor" name="detailBackgroundColor" type="color"></div>
<div class="row"><label for="airportColor">Aéroports</label><input id="airportColor" name="airportColor" type="color"></div>
<div class="row"><label for="airportLabelColor">Nom des aéroports</label><input id="airportLabelColor" name="airportLabelColor" type="color"></div>
<div class="row"><label for="cardinalLabelColor">Points cardinaux</label><input id="cardinalLabelColor" name="cardinalLabelColor" type="color"></div>
<div class="row"><label for="ordinalLabelColor">Points intermédiaires</label><input id="ordinalLabelColor" name="ordinalLabelColor" type="color"></div>
<div class="row"><label for="scopeBackgroundColor">Fond du radar</label><input id="scopeBackgroundColor" name="scopeBackgroundColor" type="color"></div>
<div class="row"><label for="scopeOutsideColor">Extérieur du radar</label><input id="scopeOutsideColor" name="scopeOutsideColor" type="color"></div></div></details></div></section><section id="styleResetSettings"><h2>Retrouver le style d’origine</h2><div class="stack"><button type="button" class="secondary" onclick="resetDefaultStyle()">Rétablir le style par défaut</button><p class="hint">Seul l’affichage est réinitialisé. Vos clés, votre Wi-Fi, votre lieu et votre vol sont conservés.</p></div></section></div></form><div id="device" class="page"><div class="page-heading"><p class="eyebrow">CONFIGURATION</p><h1>Appareil</h1><p>État, sauvegardes, mises à jour et dépannage.</p></div><section id="deviceStatus"><h2>État du radar</h2><div class="stack"><dl>
      <dt>Version</dt><dd id="version">-</dd>
      <dt>Portée (NM)</dt><dd><span id="range">-</span> NM</dd>
      <dt>Carte</dt><dd id="map">-</dd>
      <dt>Avions visibles</dt><dd id="aircraft">-</dd>
      <dt>Source des données</dt><dd id="provider">-</dd>
      <dt>Thème</dt><dd id="themeStatus">-</dd>
      <dt>Unités</dt><dd id="unitsStatus">-</dd>
      <dt>Wi-Fi</dt><dd id="wifi">-</dd>
      <dt>Adresse Wi-Fi</dt><dd id="stationIp">-</dd>
      <dt>Adresse du point d’accès</dt><dd id="setupIp">-</dd>
      <dt>Stockage</dt><dd id="storage">-</dd>
      <dt>Mémoire libre</dt><dd id="heap">-</dd>
      <dt>PSRAM</dt><dd id="psram">-</dd>
    </dl>
      <button onclick="post('/api/range/next')">Augmenter la portée</button>
      <button onclick="post('/api/range/previous')" class="secondary">Réduire la portée</button>
      <button onclick="post('/api/map/retry')" class="secondary">Relancer le chargement de la carte</button>
    </div></section><section id="deviceDiagnostics"><h2>Informations techniques</h2><div class="stack"><details><summary>Ouvrir le diagnostic</summary><div class="stack"><dl>
      <dt>Dernier redémarrage</dt><dd id="resetReason">-</dd>
      <dt>Temps de fonctionnement</dt><dd id="uptime">-</dd>
      <dt>État de la carte</dt><dd id="mapPackage">-</dd>
      <dt>Attribution</dt><dd id="attribution">-</dd>
    </dl>
      <button onclick="downloadDiagnostics()" class="secondary">Télécharger le diagnostic</button>
    </div></details></div></section><section id="backupSettings"><h2>Sauvegarder les réglages</h2><div class="stack"><p>Exportez les préférences avant de déplacer ou de modifier le radar.</p><button type="button" onclick="exportPreferences()">Télécharger les réglages</button><div class="row"><label for="prefsFile">Fichier de réglages (.json)</label><input id="prefsFile" type="file" accept=".json,application/json" data-nosave="1"></div><button type="button" class="secondary" onclick="importPreferences()">Restaurer les réglages</button><p class="hint">La sauvegarde exclut les mots de passe, les clés et les accès distants. Sur un autre radar, vous devrez les saisir à nouveau.</p></div></section><section id="firmwareSettings"><h2>Mise à jour du radar</h2><div class="stack"><form id="otaForm" onsubmit="uploadFirmware(event)"><label for="firmwareFile">Fichier du firmware (.bin)</label><input id="firmwareFile" name="firmware" type="file" accept=".bin" required><button type="submit">Installer la mise à jour</button></form><p id="otaMsg" role="status"></p><p class="hint">Gardez le radar alimenté pendant le transfert et le redémarrage. La mise à jour du programme conserve vos réglages.</p></div></section><section id="deviceActions"><h2>Redémarrage et réinitialisation</h2><div class="stack"><button type="button" class="secondary" onclick="reboot()">Redémarrer le radar</button><details><summary>Effacer la configuration</summary><div class="stack"><p>Cette action efface le Wi-Fi, les clés, le lieu, le vol et les accès distants.</p><button type="button" class="danger" onclick="factoryReset()">Effacer tous les réglages</button></div></details></div></section></div><div id="wizardFooter" class="wizard-footer" hidden><p id="wizardHint" role="status"></p><button id="wizardBack" type="button" class="secondary" onclick="wizardBackStep()">Précédent</button><button id="wizardSkip" type="button" class="secondary" onclick="wizardSkipStep()">Configurer plus tard</button><button id="wizardNext" type="button" onclick="wizardNextStep()">Continuer</button></div><button id="wizardPause" type="button" hidden onclick="exitWizard()">Reprendre plus tard</button><footer class="hint">Cartes : <a href="https://www.geoapify.com/">Geoapify</a> · © <a href="https://www.openstreetmap.org/copyright">OpenStreetMap</a> · © <a href="https://openmaptiles.org/">OpenMapTiles</a><br>Suivi : <a href="https://airframes.io/">Airframes et ses contributeurs</a> · <a href="https://www.adsbdb.com/">ADSBDB</a></footer><div id="retrySettings" class="retry-actions" hidden><button type="button" onclick="saveConfig()">Réessayer l’enregistrement</button></div><p id="saveMsg" class="feedback" role="status" aria-live="polite"></p></main><script>
let panelDirty=false;
let saveTimer=0;
let coordinateDirty=false;
let wifiScanDone=false;
let followDirty=false;
let followRevision=0;
async function pairRemote(){
  try {
    const value=JSON.parse(remotePairing.value);
    const body=new URLSearchParams({relayUrl:value.relayUrl||'',deviceId:value.deviceId||'',deviceToken:value.deviceToken||''});
    const response=await fetch('/api/remote/pair',{method:'POST',body});const data=await response.json();
    if(!data.ok)throw Error(data.error||'Association impossible');remotePairing.value='';remoteStatus.textContent='Radar associé. Connexion sécurisée en cours…';
  }catch(error){remoteStatus.textContent=error.message;}
}
async function unpairRemote(){
  const response=await fetch('/api/remote/unpair',{method:'POST'});const data=await response.json();
  remoteStatus.textContent=data.ok?'Contrôle distant déconnecté. Réglages locaux conservés.':'Déconnexion impossible';
}
async function saveRemotePhoneLink(){
  try{
    const response=await fetch('/api/remote/phone-link',{method:'POST',body:new URLSearchParams({editorUrl:remotePhoneLink.value.trim()})});
    const data=await response.json();if(!data.ok)throw Error('Lien de téléphone invalide ou stockage indisponible');
    remotePhoneLink.value='';remoteStatus.textContent='Lien du QR enregistré sur ce radar.';
  }catch(error){remoteStatus.textContent=error.message;}
}
function formIsBusy(){ return panelDirty || coordinateDirty || wifiDirty || cfgForm.contains(document.activeElement); }
let latestStatus=null,apiOnline=false,initialView=false;
let wizardActive=false,wizardStep=0,wizardBusy=false,wizardDismissed=false;
let wifiDirty=false,handoffNetwork='',handoffTimer=0;
const pendingSections=new Set();
let savingSettings=false;
const wizardSteps=[
  ['wifiSettings','Connectez le radar au Wi-Fi','Choisissez votre réseau 2,4 GHz et saisissez son mot de passe.'],
  ['locationSettings','Placez le radar sur la carte','Le radar recherchera les avions autour de ce lieu.'],
  ['mapKeySettings','Ajoutez un fond de carte','Cette étape est facultative. Vous pouvez la passer.'],
  ['airframesSettings','Activez le suivi de vol','Cette étape est facultative. Vous pouvez la passer.'],
  ['followSettings','Votre premier vol','Choisissez un vol, ou gardez cette étape pour votre prochain voyage.'],
  ['wizardReview','Tout est prêt','Vérifiez le récapitulatif. Vous pourrez ajuster chaque fonction plus tard.']
];
function showTab(id,updateHash=true){
  const aliases={followSettings:'flight',airframesSettings:'flight',setup:'network',preferences:'display',diagnostics:'device'};
  id=aliases[id]||id;
  if(!['home','network','radar','maps','flight','display','device'].includes(id)) id='home';
  if(wizardActive) exitWizard(false);
  document.querySelectorAll('.page').forEach(p=>p.classList.toggle('active',p.id===id));
  document.querySelectorAll('.tab').forEach(t=>{t.classList.toggle('active',t.dataset.page===id);t.setAttribute('aria-current',t.dataset.page===id?'page':'false');});
  if(updateHash && typeof history!=='undefined') history.replaceState(null,'','#'+id);
  if(id==='network'&&!wifiScanDone) scanWifi();
}
function wizardStorage(value){
  try{if(value===null) sessionStorage.removeItem('airspaceWizard');else if(value!==undefined) sessionStorage.setItem('airspaceWizard',String(value));else return Number(sessionStorage.getItem('airspaceWizard')||0);}catch(e){}
  return 0;
}
function startWizard(resume=false){
  wizardActive=true;wizardDismissed=false;
  const s=latestStatus;
  const connected=s?.wifiConnected&&s.wifiSsid&&s.connectedSsid===s.wifiSsid;
  wizardStep=resume&&connected?(s.locationConfigured?Math.max(2,Math.min(5,wizardStorage())):1):0;
  document.body.classList.add('wizard');wizardPanel.hidden=wizardPause.hidden=false;
  renderWizard();if(wizardStep===0&&!wifiScanDone) scanWifi();
}
function exitWizard(goHome=true){
  wizardActive=false;wizardDismissed=true;wizardBusy=false;
  password.placeholder='Laissez vide pour conserver le mot de passe';
  document.body.classList.remove('wizard');wizardPanel.hidden=wizardPause.hidden=wizardFooter.hidden=true;
  document.querySelectorAll('.wizard-current').forEach(s=>s.classList.remove('wizard-current'));
  if(goHome) showTab('home');
}
function renderWizard(){
  if(!wizardActive) return;
  if(wizardStep===0) password.placeholder=latestStatus?.wifiSsid===ssid.value&&ssid.value?'Laissez vide pour le conserver':'Mot de passe du réseau';
  if(wizardStep===4&&!latestStatus?.airframesKeyConfigured) wizardStep=3;
  const step=wizardSteps[wizardStep],s=latestStatus||{};
  document.querySelectorAll('.wizard-current').forEach(el=>el.classList.remove('wizard-current'));
  document.getElementById(step[0]).classList.add('wizard-current');
  wizardTitle.textContent=step[1];wizardDescription.textContent=step[2];
  if(wizardPanel.dataset.task!==step[0]){
    wizardPanel.dataset.task=step[0];
    wizardTitle.focus({preventScroll:true});window.scrollTo(0,0);
  }
  wizardBack.hidden=wizardStep===0;
  wizardBack.disabled=wizardStep===0||wizardBusy;
  wizardSkip.hidden=wizardStep<2||wizardStep===5;wizardSkip.disabled=wizardBusy;
  let ready=false,hint='';
  if(wizardStep===0){ready=apiOnline&&s.wifiConnected&&!wifiDirty&&(s.connectedSsid||s.wifiSsid)===s.wifiSsid;hint=ready?'Le radar est connecté. Vous pouvez continuer.':'Enregistrez le Wi-Fi, puis attendez la confirmation de connexion.';}
  if(wizardStep===1){ready=apiOnline&&s.locationConfigured&&!coordinateDirty;hint=ready?'Emplacement enregistré.':'Confirmez l’emplacement avec le bouton d’enregistrement ci-dessus.';}
  if(wizardStep===2){ready=apiOnline&&s.geoapifyKeyConfigured&&!geoapifyApiKey.value.trim()&&!clearGeoapifyApiKey.checked;hint=ready?'Clé enregistrée. Son fonctionnement est indiqué dans l’état de la carte.':'Enregistrez une clé, ou passez cette étape facultative.';}
  if(wizardStep===3){ready=apiOnline&&s.airframesKeyConfigured&&!airframesApiKey.value.trim()&&!clearAirframesApiKey.checked;hint=ready?'Clé enregistrée. Le premier suivi vérifiera l’accès à Airframes.':'Enregistrez une clé avant de configurer un vol, ou passez cette fonction.';}
  if(wizardStep===4){ready=apiOnline&&s.followEnabled&&!followDirty;hint=ready?'Vol enregistré. La recherche dépend de la date et de la couverture.':'Enregistrez le vol, ou choisissez de le configurer plus tard.';}
  if(wizardStep===5){ready=apiOnline&&s.wifiConnected&&s.locationConfigured;hint='Terminer enregistre la fin de l’assistant sur le radar.';}
  wizardFooter.hidden=wizardStep===0&&apiOnline&&!ready;
  wizardHint.textContent=apiOnline?hint:'Connexion perdue. Rejoignez le Wi-Fi indiqué sur le radar, puis scannez son QR code.';
  wizardNext.disabled=!ready||wizardBusy;wizardNext.textContent=wizardStep===5?'Terminer la configuration':'Continuer';
  wizardSummary.textContent='Wi-Fi : '+(s.wifiConnected?'connecté':'à vérifier')+'. Emplacement : '+(s.locationName||'coordonnées enregistrées')+'. Carte : '+(s.geoapifyKeyConfigured?'clé enregistrée':'à configurer plus tard')+'. Suivi : '+(s.followEnabled?'vol '+(s.followFlight||'enregistré'):s.airframesKeyConfigured?'clé prête, aucun vol activé':'à configurer plus tard')+'.';
  wizardStorage(wizardStep);
}
async function wizardNextStep(){
  renderWizard();if(wizardNext.disabled||wizardBusy) return;
  if(wizardStep===5){
    wizardBusy=true;renderWizard();
    if(await postConfig(new URLSearchParams({partial:'1',setupCompleted:'1'}),'Configuration terminée.')){wizardStorage(null);exitWizard();}
    wizardBusy=false;renderWizard();return;
  }
  ++wizardStep;renderWizard();
}
function wizardBackStep(){if(wizardBusy||wizardStep===0)return;wizardStep=wizardStep===5&&!latestStatus?.airframesKeyConfigured?3:wizardStep-1;renderWizard();}
function wizardSkipStep(){if(wizardBusy||wizardStep<2||wizardStep>4)return;wizardStep=wizardStep===2?3:5;renderWizard();}
function updateRangeValues(){
  document.querySelectorAll('input[type="range"]').forEach(el=>{
    const out=document.getElementById(el.id+'Value');if(!out)return;
    const percent=['brightness','mapBrightness','aircraftIconScale','aircraftTextScale','airportLabelScale','labelBackplateOpacity'].includes(el.id);
    out.textContent=(el.id==='brightness'?Math.round(Number(el.value)*100/255):el.value)+(percent?' %':el.id==='sweepSecondsPerRotation'?' s':'');
  });
}
function updateOverview(s){
  wifiNext.textContent=s.setupApActive||!s.wifiConnected?'Suivant':'Enregistrer et connecter';
  connectionBadge.textContent=s.wifiConnected?'Radar connecté':'Configuration du Wi-Fi';
  overviewWifi.textContent=s.wifiConnected?'Wi-Fi connecté':'Wi-Fi à connecter';
  overviewLocation.textContent=s.locationConfigured?(s.locationName||'Emplacement enregistré'):'Emplacement à confirmer';
  overviewMap.textContent=s.geoapifyKeyConfigured?'Clé de carte enregistrée':'Carte facultative';
  overviewFlight.textContent=s.airframesKeyConfigured?(s.followEnabled?'Vol '+s.followFlight:'Prêt à choisir un vol'):'Clé Airframes à ajouter';
  overviewFlightDetail.textContent=s.followEnabled?(s.followStatus||'Recherche du vol'):s.airframesKeyConfigured?'Votre accès est enregistré. Choisissez le prochain voyage.':'Commencez par créer et enregistrer votre clé.';
  overviewDisplay.textContent='Un écran à votre goût';
  setupSummary.textContent=s.setupCompleted?'Configuration initiale terminée. L’assistant peut être relancé à tout moment.':'L’assistant vous guide dans l’ordre, sans imposer les fonctions facultatives.';
  wifiSetupStatus.textContent=s.wifiConnected?'Connecté à '+(s.connectedSsid||s.wifiSsid):'En attente de connexion. Enregistrez votre réseau et patientez.';
  locationStatus.textContent=s.locationConfigured?'Emplacement enregistré.':'Cet emplacement doit être confirmé avant de terminer l’assistant.';
  mapKeyStatus.textContent=s.geoapifyKeyConfigured?'Clé Geoapify enregistrée sur le radar.':'Aucune clé de carte. Le radar peut être utilisé sans fond de carte.';
  mapStyleFields.disabled=!s.geoapifyKeyConfigured;mapStyleFields.hidden=!s.geoapifyKeyConfigured;
  mapPrerequisite.textContent=s.geoapifyKeyConfigured?'Les changements de cette section sont enregistrés automatiquement.':'Enregistrez d’abord une clé Geoapify pour changer le fond de carte.';
  flightFields.disabled=!s.airframesKeyConfigured;flightFields.hidden=!s.airframesKeyConfigured;
  flightPrerequisite.textContent=s.airframesKeyConfigured?'Accès enregistré. Renseignez le vol, puis utilisez « Enregistrer le vol ».':'Enregistrez d’abord la clé Airframes dans la section précédente pour débloquer ces réglages.';
  renderWizard();
}
async function refresh(){
  try{
    const r=await fetch('/api/status',{cache:'no-store'});
    if(r.ok===false) throw Error('status');
    const s=await r.json();latestStatus=s;apiOnline=true;
    updateOverview(s);
    if(handoffNetwork) updateHandoff(s);
    if(!initialView){
      initialView=true;
      showTab(typeof location!=='undefined'?location.hash.slice(1):'home',false);
      if(s.setupCompleted===false&&!wizardDismissed) startWizard(true);
    }
    followStatus.textContent=s.followStatus||'Suivi désactivé';
    airframesApiKey.placeholder=s.airframesKeyConfigured?'Clé enregistrée — laissez vide pour la conserver':'Collez votre clé Airframes';
    airframesKeyStatus.textContent=s.airframesKeyConfigured?'Clé Airframes enregistrée sur le radar.':'Une clé Airframes est nécessaire avant de choisir un vol.';
    remoteStatus.textContent=s.remote?.message||'Contrôle à distance non associé';
    if(!followDirty && !document.getElementById('followSettings').contains(document.activeElement)){
      followEnabled.checked=!!s.followEnabled;
      followAutoSwitch.checked=s.followAutoSwitch!==false;
      followName.value=s.followName||'Phil';
      followFlight.value=s.followFlight||'';
      followCallsign.value=s.followCallsign||'';
      followDate.value=s.followDate||'';
    }
    version.textContent=s.version??'-';
    range.textContent=s.rangeNm??'-';
    map.textContent=s.mapEnabled?'On':'Off';
    aircraft.textContent=s.aircraftVisible??0;
    provider.textContent=s.providerStatus??'-';
    themeStatus.textContent=s.theme??'-';
    unitsStatus.textContent=s.units??'-';
    wifi.textContent=s.wifiConnected?'Connected to '+(s.wifiSsid||'Wi-Fi'):(s.setupApActive?'Setup hotspot active':'Disconnected - sans mot de passe setup on radar');
    stationIp.textContent=s.stationIp||'-';
    setupIp.textContent=s.setupIp||'Hotspot off';
    storage.textContent=(s.fsUsed??0)+' / '+(s.fsTotal??0);
    heap.textContent=s.freeHeap??'-';
    psram.textContent=s.freePsram??'-';
    resetReason.textContent=s.resetReason??'-';
    uptime.textContent=Math.floor((s.uptimeMs??0)/1000)+' s';
    mapPackage.textContent=s.map?.status||'-';
    attribution.textContent=s.map?.attribution||'-';
    if(!formIsBusy()){
      ssid.value=s.wifiSsid||ssid.value||'';
      lat.value=s.locationConfigured===false?'':(s.homeLat??lat.value);
      lon.value=s.locationConfigured===false?'':(s.homeLon??lon.value);
      timezone.value=s.locationConfigured===false?(Intl.DateTimeFormat().resolvedOptions().timeZone||'UTC'):(s.timeZone||timezone.value||'Europe/Paris');
      locationLabel.value=s.locationName||'';
      geoapifyApiKey.placeholder=s.geoapifyKeyConfigured?'Clé enregistrée — laissez vide pour la conserver':'Collez la clé copiée sur Geoapify';
      mapStyle.value=s.mapStyle||'dark_matter';
      mapBrightness.value=s.mapBrightness??100;
      units.value=s.units||'nm';
      providerMode.value=s.providerMode||'auto';
      aircraftLabelMode.value=s.aircraftLabelMode||'basic';
      if(document.activeElement!==highlightCallsign) highlightCallsign.value=s.highlightCallsign||'';
      highlightColor.value=s.highlightColor||'#FF00FF';
      rangeNm.value=String(s.rangeNm||20);
      airportsEnabled.checked=!!s.airportsEnabled;
      airportLabelsEnabled.checked=s.airportLabelsEnabled!==false;
      rangeRingsEnabled.checked=!!s.rangeRingsEnabled;
      scopeEdgeEnabled.checked=s.scopeEdgeEnabled!==false;
      cardinalLabelsEnabled.checked=s.cardinalLabelsEnabled!==false;
      ordinalLabelsEnabled.checked=!!s.ordinalLabelsEnabled;
      rangeRingLabelsEnabled.checked=!!s.rangeRingLabelsEnabled;
      crosshairEnabled.checked=s.crosshairEnabled!==false;
      trailsEnabled.checked=!!s.trailsEnabled;
      sweepLineEnabled.checked=s.sweepLineEnabled!==false;
      showGroundAircraft.checked=!!s.showGroundAircraft;
      aircraftIconScale.value=s.aircraftIconScale??s.uiScale??100;
      aircraftTextScale.value=s.aircraftTextScale??s.uiScale??100;
      aircraftLabelSpacing.value=s.aircraftLabelSpacing??28;
      fontStyle.value=String(s.fontStyle??0);
      displayRotation.value=String(s.displayRotation??0);
      displayRotationLabel.textContent=((Number(displayRotation.value)||0)*90)+'°';
      labelBackplateOpacity.value=s.labelBackplateOpacity??70;
      sweepSecondsPerRotation.value=s.sweepSecondsPerRotation??1;
      rangeRingStyle.value=String(s.rangeRingStyle??0);
      rangeRingThickness.value=s.rangeRingThickness??1;
      scopeEdgeThickness.value=s.scopeEdgeThickness??1;
      crosshairStyle.value=String(s.crosshairStyle??0);
      crosshairThickness.value=s.crosshairThickness??1;
      sweepFadeWidthDeg.value=s.sweepFadeWidthDeg??24;
      airportIconType.value=String(s.airportIconType??0);
      airportLabelScale.value=s.airportLabelScale??100;
      aircraftColor.value=s.aircraftColor||'#FFE000';
      sweepColor.value=s.sweepColor||'#48EBAA';
      trailColor.value=s.trailColor||'#36444E';
      labelColor.value=s.labelColor||'#EEF6F2';
      altitudeLabelColor.value=s.altitudeLabelColor||s.detailLabelColor||'#9CB2B8';
      speedLabelColor.value=s.speedLabelColor||s.detailLabelColor||'#9CB2B8';
      detailBackgroundColor.value=s.detailBackgroundColor||s.waterColor||'#11181D';
      scopeBackgroundColor.value=s.scopeBackgroundColor||'#20FF36';
      scopeOutsideColor.value=s.scopeOutsideColor||'#000000';
      airportColor.value=s.airportColor||'#FFD666';
      airportLabelColor.value=s.airportLabelColor||s.airportColor||'#FFD666';
      cardinalLabelColor.value=s.cardinalLabelColor||s.labelColor||'#28F26E';
      ordinalLabelColor.value=s.ordinalLabelColor||s.cardinalLabelColor||s.labelColor||'#28F26E';
      brightness.value=s.brightness??210;
      updateRangeValues();
    }
  }catch(e){ apiOnline=false;connectionBadge.textContent='Radar injoignable';provider.textContent='Connexion interrompue';renderWizard(); }
  return apiOnline;
}
async function post(url){ await fetch(url,{method:'POST'}); refresh(); }
function downloadDiagnostics(){ location.href='/api/diagnostics'; }
function exportPreferences(){ location.href='/api/config/export'; }
function selectWifiNetwork(){
  ssid.parentElement.classList.toggle('manual-ssid',!!ssidSelect.value);
  if(!ssidSelect.value){ssid.focus();return;}
  ssid.value=ssidSelect.value;
  wifiDirty=true;renderWizard();
  if(!wizardActive) saveMsg.textContent='Réseau modifié.';
}
async function scanWifi(){
  wifiScanDone=true;
  const previous=ssid.value||'';
  ssidSelect.innerHTML='<option value="">Recherche des réseaux…</option>';
  try{
    const r=await fetch('/api/wifi/scan',{cache:'no-store'});
    const j=await r.json();
    if(j.scanning){
      ssidSelect.innerHTML='<option value="">Recherche des réseaux…</option>';
      setTimeout(scanWifi,1000);
      return;
    }
    const networks=j.networks||[];
    let html='<option value="">Saisir le nom du réseau manuellement</option>';
    if(previous) html+='<option value="'+escapeHtml(previous)+'">'+escapeHtml(previous)+' (enregistré)</option>';
    networks.forEach(n=>{
      const lock=n.secure?' sécurisé':' sans mot de passe';
      html+='<option value="'+escapeHtml(n.ssid)+'">'+escapeHtml(n.ssid)+'  '+n.rssi+' dBm'+lock+'</option>';
    });
    ssidSelect.innerHTML=html;
    if(previous) ssidSelect.value=previous;
  }catch(e){
    ssid.parentElement.classList.remove('manual-ssid');
    ssidSelect.innerHTML='<option value="">Recherche impossible — saisissez le nom du réseau</option>';
  }
}
function escapeHtml(v){
  return String(v).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
}
async function importPreferences(){
  const file=prefsFile.files&&prefsFile.files[0];
  if(!file){
    saveMsg.textContent='Choisissez d’abord un fichier de réglages JSON.';
    return;
  }
  saveMsg.textContent='Restauration des réglages…';
  try{
    const text=await file.text();
    const r=await fetch('/api/config/import',{method:'POST',headers:{'Content-Type':'application/json'},body:text});
    const j=await r.json().catch(()=>({ok:false,error:r.status}));
    saveMsg.textContent=j.ok?'Réglages restaurés.':'Restauration impossible : '+(j.error||r.status);
    if(j.ok) setTimeout(()=>refresh(),1200);
  }catch(e){
    saveMsg.textContent='Restauration impossible : unable to read or send file.';
  }
}
async function saveConfig(){
  if(savingSettings||!apiOnline) return;
  savingSettings=true;
  try{
    while(pendingSections.size){
      const id=pendingSections.values().next().value;
      pendingSections.delete(id);
      const body=new URLSearchParams({partial:'1'});
      document.getElementById(id).querySelectorAll('input[name],select[name]').forEach(el=>{
        if(el.dataset.nosave==='1'||el.type==='password'||el.type==='file')return;
        body.set(el.name,el.type==='checkbox'?(el.checked?'1':'0'):el.value);
      });
      if(!await postConfig(body,'Réglages enregistrés.')){pendingSections.add(id);break;}
    }
  }finally{savingSettings=false;panelDirty=pendingSections.size>0;retrySettings.hidden=!panelDirty;}
}
async function postConfig(params, okText){
  saveMsg.textContent='Enregistrement…';
  try{
    params.set('mapEnabled','1');
    const r=await fetch('/api/config',{method:'POST',body:params});
    const j=await r.json().catch(()=>null);
    if(!j&&r.ok&&params.has('ssid')&&handoffNetwork) return null;
    if(!j){saveMsg.textContent='Réponse du radar illisible.';return false;}
    saveMsg.textContent=j.ok?okText:'Échec de l’enregistrement : '+(j.error||r.status);
    if(j.ok){
      const message=saveMsg.textContent;
      setTimeout(()=>{if(saveMsg.textContent===message)saveMsg.textContent='';},4500);
      if(!params.has('ssid')) await refresh();
    }
    return !!j.ok;
  }catch(e){
    if(params.has('ssid')&&handoffNetwork) return null;
    saveMsg.textContent='Enregistrement impossible : le radar est injoignable.';
    return false;
  }
}
async function saveFollow(){
  if(!latestStatus?.airframesKeyConfigured){saveMsg.textContent='Enregistrez d’abord votre clé Airframes.';return false;}
  const revision=followRevision;
  const body=new URLSearchParams({partial:'1',followEnabled:followEnabled.checked?'1':'0',
    followAutoSwitch:followAutoSwitch.checked?'1':'0',followName:followName.value.trim(),
    followFlight:followFlight.value.replace(/\s/g,'').toUpperCase(),
    followCallsign:followCallsign.value.replace(/\s/g,'').toUpperCase(),followDate:followDate.value});
  if(await postConfig(body,'Vol enregistré.')) {
    if(revision===followRevision) followDirty=false;
    else saveMsg.textContent='Vol enregistré. Les nouvelles modifications restent à enregistrer.';
    await refresh();
  }
}
async function saveAirframesKey(){
  const submitted=airframesApiKey.value.trim(),clear=clearAirframesApiKey.checked;
  const body=new URLSearchParams({partial:'1',airframesApiKey:submitted});
  if(clear) body.set('clearAirframesApiKey','1');
  if(await postConfig(body,clear?'Clé Airframes retirée.':'Clé Airframes enregistrée.')){
    // Keep any new draft entered while the save request was in flight.
    if(airframesApiKey.value.trim()===submitted) airframesApiKey.value='';
    if(clearAirframesApiKey.checked===clear) clearAirframesApiKey.checked=false;
    refresh();
  }
}
function updateHandoff(s){
  const ip=s.stationIp;
  if(!s.wifiConnected||s.connectedSsid!==handoffNetwork||!ip||ip===s.setupIp||ip==='0.0.0.0'||
     !/^([0-9]{1,3}\.){3}[0-9]{1,3}$/.test(ip)||ip.split('.').some(n=>Number(n)>255)) return;
  clearTimeout(handoffTimer);
  if(!homeAddress.hidden){
    homeAddress.href=homeAddress.textContent='http://'+ip+'/';
    handoffTitle.textContent='Le radar est connecté';
    handoffHint.textContent='Rejoignez ce Wi-Fi sur le téléphone, puis ouvrez cette adresse dans votre navigateur.';
    qrHelp.textContent='Si la fenêtre se ferme, scannez le QR code du radar. Un appui long sur l’adresse permet aussi de la copier.';
    return;
  }
  radarLink.href='http://'+ip+'/';
  radarLink.hidden=false;
  handoffTitle.textContent='Le radar est connecté';
  handoffHint.textContent='Rejoignez ce Wi-Fi sur votre téléphone, puis touchez le bouton ci-dessous.';
  qrHelp.textContent='Si la page ne s’ouvre pas, scannez le nouveau QR code du radar.';
}
function returnToWifi(){
  clearTimeout(handoffTimer);
  handoffNetwork='';wifiHandoff.hidden=true;
  saveMsg.textContent='';ssidSelect.focus();refresh();
}
function showQrHelp(){
  if(!handoffNetwork||!radarLink.hidden||homeAddress.textContent) return;
  handoffTitle.textContent='Scannez le nouveau QR code';
  handoffHint.textContent='Quand le radar affiche votre réseau, rejoignez-le sur le téléphone et scannez le code avec l’appareil photo.';
  qrHelp.textContent='Si le radar affiche toujours DesktopAirspace-Setup, vérifiez le mot de passe du Wi-Fi.';
}
async function saveWifi(confirmed=false){
  const network=ssid.value.trim(),secret=password.value;
  if(!network){saveMsg.textContent='Choisissez ou saisissez le nom du réseau.';return false;}
  const changing=network!==latestStatus?.wifiSsid;
  if(changing&&!secret&&!wifiOpenNetwork.checked){saveMsg.textContent='Saisissez le mot de passe du nouveau réseau, ou cochez « sans mot de passe ».';return false;}
  const body=new URLSearchParams({partial:'1',ssid:network});
  if(secret||wifiOpenNetwork.checked){body.set('wifiUpdate','1');body.set('password',wifiOpenNetwork.checked?'':secret);}
  const switchNetwork=latestStatus?.setupApActive||!latestStatus?.wifiConnected;
  if(!confirmed&&switchNetwork){
    homeNetwork.textContent=network;
    handoffTitle.textContent='Le radar va changer de réseau';
    handoffHint.textContent='La connexion à DesktopAirspace-Setup va se couper. Après confirmation, gardez cette page ouverte et attendez le bouton « Continuer la configuration ».';
    qrHelp.textContent='Si le bouton n’apparaît pas, rejoignez ce Wi-Fi et scannez le nouveau QR code du radar avec l’appareil photo du téléphone.';
    homeAddress.hidden=!latestStatus?.setupApActive;homeAddress.textContent='';
    if(!homeAddress.hidden){
      handoffHint.textContent='La connexion va se couper et cette fenêtre peut se fermer. Vous pourrez reprendre sur le Wi-Fi de la maison.';
      qrHelp.textContent='Après confirmation, rejoignez ce réseau sur le téléphone. Scannez le nouveau QR code du radar avec l’appareil photo pour reprendre la configuration.';
    }
    confirmWifi.hidden=false;editWifi.textContent='Modifier le réseau';
    radarLink.hidden=true;radarLink.removeAttribute('href');
    wifiHandoff.hidden=false;
    wifiHandoff.focus({preventScroll:true});window.scrollTo(0,0);
    return;
  }
  if(confirmed){
    if(confirmWifi.hidden||wifiHandoff.hidden) return;
    if(network!==homeNetwork.textContent){returnToWifi();return;}
    confirmWifi.hidden=true;
    handoffNetwork=network;
    handoffTitle.textContent='Connexion en cours';
    handoffHint.textContent='Gardez cette page ouverte. Le bouton « Continuer la configuration » apparaîtra dès que le radar aura transmis son adresse.';
    if(!homeAddress.hidden){
      handoffHint.textContent='Quand le radar affiche votre réseau, rejoignez-le sur le téléphone puis scannez le nouveau QR code du radar.';
    }
    editWifi.textContent='Vérifier le Wi-Fi';
    handoffTimer=setTimeout(showQrHelp,10000);
    for(const ms of [1000,2500,4000,5500]) setTimeout(()=>{
      if(handoffNetwork===network&&radarLink.hidden&&!homeAddress.textContent&&apiOnline) refresh();
    },ms);
  }
  const ok=await postConfig(body,'Wi-Fi enregistré.');
  if(confirmed&&ok===false&&handoffNetwork===network){
    clearTimeout(handoffTimer);
    wifiHandoff.hidden=true;handoffNetwork='';ssidSelect.focus();
    return false;
  }
  if(ok&&ssid.value.trim()===network&&password.value===secret){password.value='';wifiOpenNetwork.checked=false;wifiDirty=false;}
  if(!confirmed) await refresh();
  return ok;
}
async function saveMapKey(){
  const submitted=geoapifyApiKey.value.trim(),clear=clearGeoapifyApiKey.checked;
  const body=new URLSearchParams({partial:'1',geoapifyApiKey:submitted});
  if(clear) body.set('clearGeoapifyApiKey','1');
  if(await postConfig(body,clear?'Clé de carte retirée.':'Clé de carte enregistrée.')){
    if(geoapifyApiKey.value.trim()===submitted)geoapifyApiKey.value='';
    if(clearGeoapifyApiKey.checked===clear)clearGeoapifyApiKey.checked=false;
    await refresh();
  }
}
async function applyLocation(){
  try{
    const la=readCoordinate(lat.value,-90,90,'Latitude');
    const lo=readCoordinate(lon.value,-180,180,'Longitude');
    lat.value=la.toFixed(6);
    lon.value=lo.toFixed(6);
  }catch(e){
    saveMsg.textContent=e.message;
    return;
  }
  saveMsg.textContent='Enregistrement du lieu…';
  const body=new URLSearchParams();
  body.set('partial','1');
  body.set('lat',lat.value);
  body.set('lon',lon.value);
  const zone=timezone.value.trim();
  try{new Intl.DateTimeFormat('fr',{timeZone:zone});}catch(e){saveMsg.textContent='Fuseau inconnu. Exemple : Europe/Paris ou America/Toronto.';return false;}
  body.set('timezone',zone);body.set('name',locationLabel.value.trim());body.set('locationConfirmed','1');
  const draft=[lat.value,lon.value,timezone.value,locationLabel.value].join('|');
  const ok=await postConfig(body,'Emplacement enregistré.');
  if(ok&&draft===[lat.value,lon.value,timezone.value,locationLabel.value].join('|'))coordinateDirty=false;
  await refresh();return ok;
}
function readCoordinate(value,min,max,label){
  if(!String(value).trim()) throw new Error(label+' : indiquez une coordonnée.');
  const n=Number(String(value).trim().replace(',','.'));
  if(!Number.isFinite(n) || n<min || n>max) throw new Error(label+' : indiquez un nombre compris entre '+min+' et '+max+'.');
  return n;
}
function scheduleSave(delay,target){
  const section=target?.closest('section');if(!section)return;
  pendingSections.add(section.id);panelDirty=true;
  saveMsg.textContent='Modification en cours d’enregistrement…';clearTimeout(saveTimer);
  saveTimer=setTimeout(()=>saveConfig(),delay||700);
}
function scheduleCoordinateSave(){coordinateDirty=true;saveMsg.textContent='Emplacement modifié. Enregistrez-le pour l’appliquer.';renderWizard();}
function usePhoneTimezone(){
  try{timezone.value=Intl.DateTimeFormat().resolvedOptions().timeZone;scheduleCoordinateSave();}catch(e){saveMsg.textContent='Saisissez votre fuseau horaire manuellement.';}
}
function offerMapPosition(message){
  locationHelp.textContent=message+' Pour une saisie manuelle, dans Plans ou Google Maps, appuyez longuement sur votre position, copiez les coordonnées et collez-les ci-dessous.';
  locationPaste.hidden=false;
}
function parseMapPoint(raw){
  let value=raw.trim().replace(/[−–]/g,'-').replace(/[\u200e\u200f\u2066-\u2069]/g,'');
  if(/^https?:\/\//i.test(value)){
    try{
      const params=new URL(value).searchParams;
      value=params.get('coordinate')||params.get('ll')||params.get('q')||params.get('query')||'';
    }catch{return null;}
  }
  value=value.replace(/^\(([\s\S]*)\)$/,'$1').replace(/[′’]/g,"'").replace(/[″”]/g,'"').trim();
  if(value.includes("'")){
    let invalid=false;
    value=value.replace(/(\d+)\s*°\s*(\d+(?:[.,]\d+)?)\s*'(?:\s*(\d+(?:[.,]\d+)?)\s*")?\s*([NSEWO])/gi,(_,deg,min,sec,dir)=>{
      const m=Number(min.replace(',','.')),s=Number((sec||'0').replace(',','.'));
      if(m>=60||s>=60) invalid=true;
      return (Number(deg)+m/60+s/3600).toFixed(6)+dir+' ';
    }).trim();
    if(invalid)return null;
  }
  value=value.replace(/\s*°/g,'');
  const pair=value.match(/^([+-]?\d+(?:[.,]\d+)?)\s*([NS])?(?:\s*[,;]\s*|\s+)([+-]?\d+(?:[.,]\d+)?)\s*([EOW])?$/i);
  if(!pair)return null;
  function axis(number,direction){
    const n=Number(number.replace(',','.'));
    if(!direction)return n;
    return /[SOW]/i.test(direction)?-Math.abs(n):n<0?NaN:n;
  }
  const a=axis(pair[1],pair[2]),b=axis(pair[3],pair[4]);
  return Math.abs(a)<=90&&Math.abs(b)<=180?[a,b]:null;
}
function fillCoordinates(value=coordinates.value){
  const point=parseMapPoint(value);
  if(!point){
    locationHelp.textContent='Collez la latitude et la longitude, par exemple 48.8566, 2.3522.';
    return;
  }
  lat.value=String(point[0]);
  lon.value=String(point[1]);
  scheduleCoordinateSave();
  locationHelp.textContent='Vérifiez les coordonnées, puis enregistrez cet emplacement.';
  return true;
}
document.querySelectorAll('#lat,#lon').forEach(field=>field.addEventListener('paste',event=>{
  const value=event.clipboardData?.getData('text/plain');
  if(value&&parseMapPoint(value)){
    event.preventDefault();
    fillCoordinates(value);
  }
}));
const positionOrigin='https://pbouffaut.github.io';
let positionWindow=null;
function suggestPosition(latitude,longitude){
  lat.value=latitude.toFixed(6);
  lon.value=longitude.toFixed(6);
  locationPaste.hidden=true;
  scheduleCoordinateSave();
  locationHelp.textContent='Position reçue. Vérifiez-la, puis enregistrez cet emplacement.';
}
window.addEventListener('message',event=>{
  if(!positionWindow||event.source!==positionWindow||event.origin!==positionOrigin||event.data?.type!=='radar-position')return;
  const {lat,lon}=event.data;
  if(!Number.isFinite(lat)||!Number.isFinite(lon)||Math.abs(lat)>90||Math.abs(lon)>180)return;
  suggestPosition(lat,lon);
  positionWindow.postMessage('position-received',positionOrigin);
  positionWindow=null;
});
function usePhoneLocation(){
  if(!window.isSecureContext||!navigator.geolocation){
    if(!latestStatus?.wifiConnected||latestStatus.setupApActive){
      offerMapPosition('Ouvrez la page sur le Wi-Fi de la maison pour partager votre position.');
      return;
    }
    positionWindow=window.open(positionOrigin+'/airspace-position/#'+location.origin,'_blank');
    offerMapPosition(positionWindow?'Autorisez la localisation dans la nouvelle page. Si elle ne charge pas, vérifiez votre accès Internet.':'Autorisez les fenêtres dans Safari et réessayez.');
    return;
  }
  locationHelp.textContent='Autorisez la localisation sur votre téléphone.';
  navigator.geolocation.getCurrentPosition(pos=>suggestPosition(pos.coords.latitude,pos.coords.longitude),
    e=>offerMapPosition(e.code===1?'Accès à la position refusé.':'Position indisponible.'),{timeout:10000,maximumAge:60000});
}
function clamp(n,min,max){ return Math.max(min,Math.min(max,n)); }
async function rotateScreen(){
  const next=((Number(displayRotation.value)||0)+1)%4;
  displayRotation.value=String(next);
  displayRotationLabel.textContent=(next*90)+'°';
  pendingSections.add('displaySettings');panelDirty=true;await saveConfig();
}
async function reboot(){
  saveMsg.textContent='Rebooting... reconnect on your Wi-Fi. The setup hotspot stays off until sans mot de passeed on the radar.';
  await fetch('/api/reboot',{method:'POST'});
}
async function uploadFirmware(event){
  event.preventDefault();
  otaMsg.textContent='Transfert en cours… Gardez le radar alimenté.';
  const body=new FormData(otaForm);
  const r=await fetch('/api/ota',{method:'POST',body});
  const j=await r.json().catch(()=>({ok:false,error:r.status}));
  otaMsg.textContent=j.ok?'Mise à jour installée. Le radar redémarre.':'Mise à jour impossible : '+(j.error||r.status);
}
async function factoryReset(){
  if(!confirm('Effacer tous les réglages, y compris Wi-Fi, clés et accès distants ?')) return;
  const r=await fetch('/api/factory-reset',{method:'POST'});
  const j=await r.json();
  saveMsg.textContent=j.ok?'Réglages effacés. Redémarrage…':'La réinitialisation a échoué.';
}
async function resetDefaultStyle(){
  if(!confirm('Rétablir le style d’origine ? Le Wi-Fi, les clés et le vol seront conservés.')) return;
  saveMsg.textContent='Rétablissement du style…';
  try{
    const r=await fetch('/api/style-reset',{method:'POST'});
    const j=await r.json().catch(()=>({ok:false,error:r.status}));
    saveMsg.textContent=j.ok?'Style d’origine rétabli.':'Impossible de rétablir le style : '+(j.error||r.status);
    if(j.ok) refresh();
  }catch(e){
    saveMsg.textContent='Impossible de rétablir le style : panel cannot reach device.';
  }
}
function handleSettingsEdit(e){
  const el=e.target;updateRangeValues();
  if(el.closest('#airframesSettings')||el.closest('#mapKeySettings')){renderWizard();return;}
  if(el.closest('#followSettings')){followDirty=true;++followRevision;renderWizard();return;}
  if(el.closest('#wifiSettings')){wifiDirty=true;if(!wizardActive) saveMsg.textContent='Wi-Fi modifié.';renderWizard();return;}
  if(el===coordinates)return;
  if(el.closest('#locationSettings')){scheduleCoordinateSave();return;}
  if(el.dataset.nosave==='1'||el.type==='password'||el.type==='file')return;
  if(e.type==='input'&&el.type==='color')return;
  scheduleSave(el.type==='range'?350:250,el);
}
cfgForm.addEventListener('input',handleSettingsEdit);
cfgForm.addEventListener('change',handleSettingsEdit);
window.addEventListener('hashchange',()=>showTab(location.hash.slice(1),false));
refresh(); setInterval(refresh,5000);
</script></body></html>
)HTML"
