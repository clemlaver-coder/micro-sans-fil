# Micro sans fil

Votre appareil devient un micro pour votre enceinte : le micro est capté, puis renvoyé dans la sortie audio de l'appareil (l'enceinte connectée en Bluetooth sur téléphone, l'enceinte branchée en jack sur PC).

Le projet contient **trois versions** de la même application :

- une **application Android native** (APK, code Java, sans navigateur) : le micro du téléphone sort sur l'enceinte Bluetooth ;
- une **application PC Windows native** (EXE, code C++ Win32, sans installation) : le micro de l'ordinateur sort sur l'enceinte branchée en jack (ou un casque) ;
- une **application web installable** (PWA), pour les iPhone ou pour essayer sans installer de fichier.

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

## Application PC (Windows)

**Télécharger l'EXE :** https://clemlaver-coder.github.io/micro-sans-fil/micro-sans-fil-pc.exe

Autre lien (page Releases) : https://github.com/clemlaver-coder/micro-sans-fil/releases/latest

Installation et utilisation :

1. Téléchargez le fichier `micro-sans-fil-pc.exe` sur l'ordinateur.
2. Double-cliquez dessus. Si Windows affiche « Windows a protégé votre ordinateur » (SmartScreen, car le programme n'est pas signé), cliquez sur « Informations complémentaires » puis « Exécuter quand même ».
3. Branchez l'enceinte sur la prise jack (ou un casque) de l'ordinateur : elle devient la sortie audio par défaut de Windows.
4. Cliquez sur le gros bouton et parlez près du micro : votre voix sort sur l'enceinte.

Caractéristiques de l'EXE :

- Windows 10 ou Windows 11, 64 bits. Aucune installation : un seul fichier.
- Aucune connexion Internet nécessaire. Le programme ne demande aucune permission. Si Windows bloque le micro, autorisez l'accès au micro dans Paramètres → Confidentialité et sécurité → Micro.
- Le son sort sur la **sortie audio par défaut** de Windows : l'enceinte branchée en jack, un casque ou les haut-parleurs internes. Le nom de la sortie utilisée est affiché en bas de la fenêtre.
- Si vous changez d'enceinte, faites-le avant d'activer le micro (sinon, arrêtez puis réactivez le micro).
- **Seuil minimum réglable** (curseur « Seuil minimum », de −60 dB à −20 dB) : en dessous de ce niveau, le son est coupé. Plus le curseur est à droite, plus le bruit de fond est coupé.
- **Bouton « Mesurer le bruit ambiant »** : restez silencieux 2 secondes. L'application mesure le bruit de fond et règle le seuil automatiquement (bruit mesuré + 6 dB).
- **Réduction de bruit renforcée** : filtre passe-haut et passe-bas (grondement grave et souffle aigu coupés) et atténuation progressive autour du seuil.
- Les réglages (volume, mode, filtre anti-bruit, seuil) sont mémorisés dans le registre de l'utilisateur.

Compilation locale de l'EXE (sans Visual Studio) :

```bash
# Prérequis : Node.js et zig (https://ziglang.org/download) ou mingw-w64
bash pc/build-exe.sh            # produit pc/micro-sans-fil-pc.exe
```

## Application web (PWA)

**Lien :** https://clemlaver-coder.github.io/micro-sans-fil/

1. Connectez votre enceinte en Bluetooth et montez le son média du téléphone.
2. Ouvrez le lien dans Chrome (Android) ou Safari (iPhone), puis acceptez l'accès au micro.
3. Appuyez sur le gros bouton pour activer le micro.
4. Dans le menu du navigateur, choisissez « Ajouter à l'écran d'accueil » pour installer l'application.

## Fonctions (les trois versions)

- Gros bouton pour activer le micro.
- Deux modes : **Micro ouvert** (appuyer pour couper le son) ou **Appuyer pour parler** (maintenir le bouton).
- Volume du micro de 0 à 150 %.
- **Filtre anti-bruit** : coupe le souffle et le bruit de fond quand vous ne parlez pas. Sur PC, le seuil est réglable en dB et peut être mesuré automatiquement.
- Limiteur doux pour éviter la saturation, et indicateur de niveau.
- Les réglages sont mémorisés.
- L'écran reste allumé pendant l'utilisation sur Android et sur le web.

## Bon à savoir

- **Retard :** le son Bluetooth arrive toujours avec un petit décalage (environ 0,2 s). C'est normal. Sur PC avec une enceinte branchée en jack, le retard est très faible.
- **Larsen :** gardez 1 à 2 m entre le micro et l'enceinte. Ne mettez pas le micro juste devant l'enceinte.
- Le son sort sur la sortie audio que l'appareil utilise pour les médias. Connectez l'enceinte avant d'activer le micro.
- Gardez l'application ouverte pendant l'utilisation.
- La version web exige HTTPS (c'est le cas de GitHub Pages et de `localhost`).

## Développement

```bash
npm install
npm run dev       # serveur local sur http://localhost:3002
npm run build     # vérifie les types et construit l'application web dans dist/
npm run preview   # sert le dossier dist/
bash android/build-apk.sh   # construit l'APK Android
bash pc/build-exe.sh        # construit l'EXE Windows
```

Les icônes PNG et le fichier `public/icon.ico` sont générés automatiquement avant `dev`, `build`, la compilation Android et la compilation Windows par `scripts/generate-icons.mjs` (sans dépendance externe).

## Structure

- `index.html`, `src/main.ts`, `src/style.css`, `public/` : application web (PWA).
  - `src/main.ts` : capture du micro et chaîne audio (filtre passe-haut, noise gate, compresseur, volume, analyseur).
  - `public/manifest.webmanifest`, `public/sw.js` : installation comme application et cache hors ligne.
- `android/` : application Android native.
  - `src/com/clemlaver/microsansfil/MainActivity.java` : interface et logique de l'écran unique.
  - `src/com/clemlaver/microsansfil/AudioEngine.java` : chaîne audio native (AudioRecord → filtre anti-bruit → volume → AudioTrack en sortie média).
  - `src/com/clemlaver/microsansfil/MeterView.java`, `MicIconView.java` : vu-mètre et icône dessinés sur canevas.
  - `build-apk.sh` : compilation sans Gradle (aapt2, javac, d8, zipalign, apksigner).
- `pc/` : application Windows native.
  - `src/ui.h` : interface (Win32 + GDI, sans bibliothèque externe) : constantes, réglages, polices, dessin et disposition.
  - `src/main.cpp` : actions (micro, filtre, mesure du bruit), fenêtre et point d'entrée.
  - `src/audio_engine.h`, `src/audio_engine.cpp` : chaîne audio native (waveIn → filtre anti-bruit → volume → waveOut sur la sortie par défaut de Windows).
  - `src/dsp.h` : traitement du son (filtres passe-haut/passe-bas, filtre anti-bruit, volume, limiteur doux, vu-mètre).
  - `app.manifest`, `resource.h` : manifeste Windows (échelle DPI) et icône de l'exécutable.
  - `build-exe.sh` : compilation croisée avec zig ou mingw-w64 (icône, manifeste, informations de version, liaison).
- `scripts/generate-icons.mjs` : génération des icônes (PNG et ICO).
- `.github/workflows/deploy.yml` : construit l'application web, l'APK et l'EXE, publie le site, les fichiers et la version GitHub à chaque envoi sur `main`.
