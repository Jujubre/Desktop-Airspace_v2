# Commande distante indépendante

Cette partie fournit une page mobile et un relais Cloudflare Workers + KV pour
modifier le nom, le numéro, la date UTC et l’activation du suivi d’un radar.
Chaque personne déploie **son propre relais dans son propre compte**. Aucun
serveur, domaine, compte, abonnement ou identifiant du mainteneur n’est requis.
Le radar local fonctionne sans cette option.

Ce répertoire indépendant est sous licence MIT. La licence personnelle/non
commerciale du firmware parent et les conditions des fournisseurs de données
restent distinctes. Le déploiement ne modifie aucune de ces licences.

## Avant de commencer

- Node.js 22 ou plus récent, npm et un compte Cloudflare.
- Le module doit utiliser un firmware incluant `RemoteControlService`.
- Utiliser **Workers Free** et les namespaces KV classiques. Les quotas gratuits
  sont partagés avec les autres usages du compte et peuvent évoluer.

La page ne transfère que les réglages du suivi. Elle ne reçoit ni mot de passe
Wi-Fi, ni clé Geoapify, ni historique de positions GPS du module.

## Déployer son relais

Depuis ce répertoire :

```sh
npm ci
npx wrangler login --scopes account:read user:read workers_scripts:write workers_kv:write
cp wrangler.example.jsonc wrangler.local.jsonc
```

Dans **le fichier ignoré** `wrangler.local.jsonc`, remplacer provisoirement
`kv_namespaces` par `[]`, puis créer le stockage et sa liaison :

```sh
npx wrangler kv namespace create AIRSPACE_CONTROL --binding CONTROL --update-config --config wrangler.local.jsonc
npx wrangler deploy --config wrangler.local.jsonc
```

Le nom du Worker peut être changé dans ce fichier local. Utiliser l’URL HTTPS
`https://YOUR-WORKER.YOUR-SUBDOMAIN.workers.dev` renvoyée par Cloudflare.
Si plusieurs comptes sont disponibles, choisir son compte dans Wrangler ; un
éventuel `account_id` reste exclusivement dans le fichier local ignoré.

Ne jamais copier le fichier local, `.wrangler/`, les fichiers d’appairage ou les
identifiants OAuth dans Git. La configuration d’exemple contient uniquement des
substituts ; le firmware publié ne contient aucune adresse de compte Cloudflare.

## Créer un appairage

Choisir un **nouveau dossier privé** hors dépôt, ou sous `.local/` (ignoré).

```sh
node tools/provision.mjs https://YOUR-WORKER.YOUR-SUBDOMAIN.workers.dev /PRIVATE/PAIRING-DIRECTORY
```

Quatre fichiers privés sont créés avec des permissions restrictives :

- `auth-record.json` : empreintes des deux clés, à importer dans son KV.
- `kv-auth-key.txt` : nom de la clé KV `auth:…` à utiliser pour cet import.
- `device-pairing.json` : accès du module au relais.
- `private-access.json` : le même appairage et le lien de commande du téléphone.

Importer `auth-record.json` dans son namespace, avec la clé de
`kv-auth-key.txt`, via le tableau de bord KV ou la commande suivante, en
remplaçant les deux valeurs par les siennes :

```sh
npx wrangler kv key put 'auth:DEVICE_ID_FROM_PRIVATE_FILE' --binding CONTROL --path /PRIVATE/PAIRING-DIRECTORY/auth-record.json --remote --config wrangler.local.jsonc
```

Sur le même Wi-Fi que le radar :

```sh
node tools/commission.mjs /PRIVATE/PAIRING-DIRECTORY/device-pairing.json http://LOCAL-DEVICE-IP
```

Autre possibilité : coller le contenu de `device-pairing.json` dans
**Preferences → Where in the Air → Remote control / Cloudflare pairing** du
panneau local, puis toucher **Pair this radar**.

Pour afficher un QR donnant accès à la commande du téléphone sur l’écran de
Terre en rotation, utiliser plutôt `private-access.json` avec la même commande
de commissionnement. Ce choix enregistre aussi son `editorUrl` dans le stockage
privé du module. Sur un module déjà appairé, coller seulement cet `editorUrl`
dans **Private phone link for the screen QR**, puis toucher **Set phone QR link**
dans le panneau local ; cela conserve la version de commande déjà appliquée.
Toute personne qui scanne l’écran peut alors changer le vol. Le lien n’est
inclus ni dans le firmware générique, ni dans les exports ou diagnostics.
Sans ce lien optionnel, le QR ouvre le panneau local sur le même Wi-Fi.

Ouvrir ensuite `editorUrl` de `private-access.json` sur le téléphone. La clé du
lien est dans le fragment `#…`, retiré de la barre d’adresse après ouverture.
Elle est envoyée au relais uniquement dans l’en-tête d’autorisation HTTPS.
Le choix « Rester connecté » conserve cet accès dans ce navigateur ; sinon il
reste limité à la session. Garder le fichier privé pour rouvrir l’accès.

Chaque module reçoit un appairage différent. Une clé du module ne permet pas
de modifier les réglages ni d’utiliser la page du téléphone. Pour remplacer un
lien perdu/compromis, créer un nouvel appairage, appairer le module avec les
nouvelles clés et supprimer l’ancien enregistrement `auth:…` dans son KV.
Il n’est pas nécessaire de modifier ou de republier le code.

## Fonctionnement et limites

- Le radar effectue une synchronisation HTTPS par minute ; les erreurs espacent
  les tentatives. Le certificat du serveur **et son nom** sont vérifiés avec le
  bundle de certificats racines du SDK ESP32.
- Les identifiants et la dernière version appliquée sont enregistrés dans le
  stockage local du module, séparément des préférences exportées. Ils ne sont
  pas inclus dans le firmware générique. Cela ne chiffre pas physiquement la
  mémoire flash de l’ESP32.
- Seuls les champs du suivi sont modifiés. Les paramètres Wi-Fi, cartes,
  emplacement, couleurs et radar local sont conservés. Le module valide le
  message avant sauvegarde. Une version ancienne/rejouée n’annule pas une
  version déjà appliquée.
- Une modification locale du vol reste possible. Une version distante déjà
  appliquée n’est pas réappliquée à chaque lecture ; envoyer une nouvelle
  commande distante pour reprendre la main.
- L’accusé de réception part lors de la synchronisation suivant la sauvegarde.
  Le bouton « Envoyer » confirme d’abord l’enregistrement dans le relais ;
  **« Réglages appliqués »** confirme une réception passée par le radar. Le
  dernier contact n’est pas une indication en temps réel de disponibilité.
- La propagation KV peut ajouter 60 secondes ou davantage. Si le module est
  hors ligne, il conserve les réglages en cours et récupère les nouveaux à son
  retour. Aucun port entrant ni tunnel n’est nécessaire chez le destinataire.
- Une synchronisation par minute représente environ 1 440 requêtes/jour et
  jusqu’à 4 320 lectures KV/jour par module. Les contacts périodiques n’écrivent
  qu’une fois toutes les cinq minutes (environ 288 écritures/jour/module), plus
  les changements et accusés de réception. Vérifier les quotas partagés avant
  d’ajouter de nombreux modules. Aucune formule payante n’est activée par ces
  fichiers.
- La page ne vérifie pas les horaires commerciaux et n’affirme pas qu’un vol a
  décollé ou atterri. La date demandée est le jour UTC, comme dans le panneau
  local. Les sources gratuites de positions restent indépendantes du relais.

Les chemins d’appairage locaux n’acceptent que le réseau local du module et
une origine de navigateur cohérente avec son adresse IP. L’administration
locale historique et l’OTA restent sur le réseau de confiance : ne pas publier
le panneau local sur Internet. **Disconnect remote control** retire l’accès
du module ; une réinitialisation complète efface aussi cet appairage.
Ces deux actions, comme un nouvel appairage, retirent aussi le lien du QR.

## Développement et validation

```sh
npm test
npm run preview
```

La prévisualisation utilise le vrai gestionnaire Worker avec un KV de
démonstration uniquement en mémoire. Le lien affiché par la commande est local,
éphémère et n’utilise aucun compte Cloudflare. `PORT` permet de choisir un autre
port. Ne pas appairer un module réel avec ces accès de démonstration.

Le Worker ne contient aucun domaine privé, adresse de compte, clé d’API ou
enregistrement d’appairage. Les fichiers publics ne chargent ni police, ni
image, ni analytique provenant d’un tiers. Les journaux du Worker sont désactivés
par défaut, et les réponses n’incluent jamais les clés.

Documentation des services : [Workers Free](https://developers.cloudflare.com/workers/platform/pricing/),
[KV](https://developers.cloudflare.com/kv/platform/limits/),
[propagation KV](https://developers.cloudflare.com/kv/concepts/how-kv-works/).
