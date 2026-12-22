# Micro sans fil

Votre téléphone devient un micro sans fil pour votre enceinte Bluetooth : le micro du téléphone est capté, puis renvoyé dans la sortie audio du téléphone (donc dans l'enceinte connectée en Bluetooth).

Le projet contient **deux versions** de la même application :

- une **application Android native** (APK, code Java, sans navigateur) ;
- une **application web installable** (PWA), pour les iPhone ou pour essayer sans installer d'APK.

## Application Android (APK)

**Télécharger l'APK :** https://clemlaver-coder.github.io/micro-sans-fil/micro-sans-fil.apk

Autre lien (page Releases) : https://github.com/clemlaver-coder/micro-sans-fil/releases/latest

Installation sur le téléphone :

1. Ouvrez le lien de l'APK dans le navigateur du téléphone (Chrome, Firefox…).
2. Si Android le demande, autorisez l'installation d'applications inconnues pour le navigateur.
3. Ouvrez l'application « Micro sans fil ».
4. Connectez l'enceinte en Bluetooth, montez le son média, touchez le gros bouton et acceptez l'accès au micro.

Caractéristiques de l'APK :

- Android 7.0 (API 24) ou plus récent.
- Permissions demandées : uniquement `RECORD_AUDIO` (le micro). Aucune connexion Internet n'est nécessaire.
- Signé avec une clé de développement. Si une version plus récente refuse de s'installer par-dessus, désinstallez d'abord l'ancienne.
- Le son utilise la sortie média du téléphone : Android l'envoie vers l'enceinte Bluetooth connectée (A2DP). L'application affiche la sortie Bluetooth détectée.
- L'écran reste allumé tant que le micro fonctionne.

Compilation locale de l'APK (sans Android Studio) :

```bash
# Prérequis : JDK 17, Node.js, SDK Android avec platforms;android-35 et build-tools;35.0.0
export JAVA_HOME=/chemin/vers/jdk17
export ANDROID_HOME=/chemin/vers/android-sdk
bash android/build-apk.sh        # produit android/micro-sans-fil.apk
```

L'APK est aussi construit et publié automatiquement à chaque envoi sur `main` (voir `.github/workflows/deploy.yml`).

## Application web (PWA)

**Lien :** https://clemlaver-coder.github.io/micro-sans-fil/

1. Connectez votre enceinte en Bluetooth et montez le son média du téléphone.
2. Ouvrez le lien dans Chrome (Android) ou Safari (iPhone), puis acceptez l'accès au micro.
3. Appuyez sur le gros bouton pour activer le micro.
4. Dans le menu du navigateur, choisissez « Ajouter à l'écran d'accueil » pour installer l'application.

## Fonctions (les deux versions)

- Gros bouton pour activer le micro.
- Deux modes : **Micro ouvert** (appuyer pour couper le son) ou **Appuyer pour parler** (maintenir le bouton).
- Volume du micro de 0 à 150 %.
- **Filtre anti-bruit** : coupe le souffle et le bruit de fond quand vous ne parlez pas.
- Limiteur doux pour éviter la saturation, et indicateur de niveau.
- L'écran reste allumé pendant l'utilisation. Les réglages sont mémorisés.

## Bon à savoir

- **Retard :** le son Bluetooth arrive toujours avec un petit décalage (environ 0,2 s). C'est normal.
- **Larsen :** gardez 1 à 2 m entre le téléphone et l'enceinte.
- Le son sort sur la sortie audio que le téléphone utilise pour les médias. Connectez l'enceinte avant d'activer le micro.
- Gardez l'application ouverte pendant l'utilisation.
- La version web exige HTTPS (c'est le cas de GitHub Pages et de `localhost`).

## Développement

```bash
npm install
npm run dev       # serveur local sur http://localhost:3002
npm run build     # vérifie les types et construit l'application web dans dist/
npm run preview   # sert le dossier dist/
bash android/build-apk.sh   # construit l'APK Android
```

Les icônes PNG sont générées automatiquement avant `dev`, `build` et la compilation Android par `scripts/generate-icons.mjs` (sans dépendance externe).

## Structure

- `index.html`, `src/main.ts`, `src/style.css`, `public/` : application web (PWA).
  - `src/main.ts` : capture du micro et chaîne audio (filtre passe-haut, noise gate, compresseur, volume, analyseur).
  - `public/manifest.webmanifest`, `public/sw.js` : installation comme application et cache hors ligne.
- `android/` : application Android native.
  - `src/com/clemlaver/microsansfil/MainActivity.java` : interface et logique de l'écran unique.
  - `src/com/clemlaver/microsansfil/AudioEngine.java` : chaîne audio native (AudioRecord → filtre anti-bruit → volume → AudioTrack en sortie média).
  - `src/com/clemlaver/microsansfil/MeterView.java`, `MicIconView.java` : vu-mètre et icône dessinés sur canevas.
  - `build-apk.sh` : compilation sans Gradle (aapt2, javac, d8, zipalign, apksigner).
- `scripts/generate-icons.mjs` : génération des icônes.
- `.github/workflows/deploy.yml` : construit l'application web et l'APK, publie le site, l'APK et la version GitHub à chaque envoi sur `main`.
