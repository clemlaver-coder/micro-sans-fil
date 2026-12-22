# Micro sans fil

Votre téléphone devient un micro sans fil pour votre enceinte Bluetooth : le micro du téléphone est capté, puis renvoyé dans la sortie audio du téléphone (donc dans l'enceinte connectée en Bluetooth).

## Utiliser l'application

**Lien direct :** https://clemlaver-coder.github.io/micro-sans-fil/

1. Connectez votre enceinte en Bluetooth et montez le son média du téléphone.
2. Ouvrez le lien dans Chrome (Android) ou Safari (iPhone), puis acceptez l'accès au micro.
3. Appuyez sur le gros bouton pour activer le micro.
4. Parlez près du téléphone : votre voix sort sur l'enceinte.

Astuce : dans le menu du navigateur, choisissez « Ajouter à l'écran d'accueil » pour installer l'application et l'ouvrir en plein écran.

## Télécharger le code

- Bouton vert **Code** → **Download ZIP** sur la page du dépôt.
- Ou en ligne de commande : `git clone https://github.com/clemlaver-coder/micro-sans-fil.git`

## Fonctions

- Gros bouton pour activer le micro.
- Deux modes : **Micro ouvert** (appuyer pour couper le son) ou **Appuyer pour parler** (maintenir le bouton).
- Volume du micro de 0 à 150 %.
- **Filtre anti-bruit** : coupe le souffle et le bruit de fond quand vous ne parlez pas.
- Compresseur pour éviter la saturation, et indicateur de niveau.
- L'écran reste allumé pendant l'utilisation. Les réglages sont mémorisés.

## Bon à savoir

- **Retard :** le son Bluetooth arrive toujours avec un petit décalage (environ 0,2 s). C'est normal.
- **Larsen :** gardez 1 à 2 m entre le téléphone et l'enceinte.
- Le son sort sur la sortie audio que le téléphone utilise pour les médias. Connectez l'enceinte avant d'activer le micro.
- Le micro nécessite une page sécurisée (HTTPS). GitHub Pages et le serveur de développement local sur `localhost` sont acceptés par les navigateurs.

## Développement

```bash
npm install
npm run dev       # serveur local sur http://localhost:3002
npm run build     # vérifie les types et construit dans dist/
npm run preview   # sert le dossier dist/
```

Les icônes PNG sont générées automatiquement avant `dev` et `build` par `scripts/generate-icons.mjs` (sans dépendance externe).

## Structure

- `index.html` : page principale.
- `src/main.ts` : capture du micro et chaîne audio (filtre passe-haut, noise gate, compresseur, volume, analyseur).
- `src/style.css` : styles.
- `public/manifest.webmanifest`, `public/sw.js` : installation comme application (PWA) et cache hors ligne.
- `scripts/generate-icons.mjs` : génération des icônes.
- `.github/workflows/deploy.yml` : publication automatique sur GitHub Pages à chaque envoi sur `main`.
