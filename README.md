# Ryvenway Grit

Effet VST3 (Windows) **granulaire sale** avec **bruit blanc parasite**, pour Cubase.
Le son entrant est découpé en grains (jusqu'à 96 simultanés), puis sali : saturation asymétrique, bitcrush, sous-échantillonnage, bruit blanc, crépitements, coupures et ronflement électrique.

## Chaîne du signal

Entrée → tampon de 6 s → **grains** → + **parasites** → **saturation** → **bitcrush / échantillonnage** → **coupures** → filtre → mix sec/traité

## Réglages

| Section | Bouton | Rôle |
|---|---|---|
| GRAINS | Densité | Nombre de grains par seconde (1–200) |
| | Taille | Longueur d'un grain (5–500 ms) |
| | Dispersion | Jusqu'où les grains vont chercher dans le passé (0–2 s) |
| | Hauteur | Transposition des grains (±24 demi-tons) |
| | Haut. aléa | Hauteur aléatoire par grain (nuage désaccordé) |
| | Inversion | Probabilité qu'un grain soit joué à l'envers |
| | Clics | 0 = grains doux, 100 % = grains carrés qui claquent |
| | Réinjection | Les grains salis repartent dans le tampon (devient vite chaotique) |
| | FREEZE | Fige le tampon : les grains tournent sur le dernier son capturé |
| SALETÉ | Saturation | Distorsion asymétrique (0–40 dB, niveau compensé) |
| | Bits | Résolution (16 → 2 bits) |
| | Échantillon. | Fréquence simulée (48 kHz → 300 Hz), crée de l'aliasing |
| PARASITES | Bruit blanc | Quantité de bruit blanc |
| | Couleur | 0 = souffle sombre, 50 % = blanc, 100 % = sifflement aigu |
| | Suit grains | 0 = souffle constant, 100 % = le bruit n'apparaît qu'avec les grains |
| | Crépitements | Clics et craquements aléatoires (vinyle / faux contact) |
| | Coupures | Le signal décroche aléatoirement (8–100 ms) |
| | Ronflement | Bourdonnement électrique 50 Hz |
| SORTIE | Filtre | Passe-bas (300 Hz – 20 kHz) |
| | Largeur | Dispersion stéréo des grains |
| | Mix | Sec / traité |
| | Sortie | Gain final (−24 à +12 dB) |

Le bruit passe **avant** la saturation et le bitcrush : il est donc lui aussi écrasé et distordu, ce qui le rend vraiment sale.

## Presets usine

Poussière (Init) · Radio cassée · Nuage sale · Apocalypse · Cristaux givrés · Bégaiement numérique · Vieux 78 tours
(menu en haut à droite, ou menu des presets de Cubase)

## Obtenir le VST3 sans rien installer (GitHub)

1. Crée un dépôt GitHub (par ex. `Ryvenway-Grit`) et envoie-y **tout le contenu de ce dossier**.
   ⚠️ Le fichier `build.yml` doit se trouver dans **`.github/workflows/build.yml`** — sinon GitHub ne lance pas la compilation.
   Depuis le site GitHub : « Add file » → « Create new file » → tape le nom `.github/workflows/build.yml` puis colle le contenu.
2. Onglet **Actions** → « Build Windows VST3 » se lance tout seul (≈ 10 min). Sinon : « Run workflow ».
3. Une fois terminé (coche verte), ouvre l'exécution → en bas, **Artifacts** → télécharge `RyvenwayGrit-Windows`.
4. Copie le dossier `Ryvenway Grit.vst3` dans `C:\Program Files\Common Files\VST3\`, puis dans Cubase : Studio → Gestionnaire de plug-ins VST → rescanner.
   L'effet apparaît chez **Ryvenway** (catégorie Distorsion / Modulation), en insert sur n'importe quelle piste.

## Compiler sur ton PC (optionnel)

Prérequis : Visual Studio 2022 (charge « Développement desktop en C++ »), CMake ≥ 3.22, Git.

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

Le VST3 se trouve ensuite dans `build/RyvenwayGrit_artefacts/Release/VST3/`.

## Fichiers

- `GritEngine.h` — tout le moteur audio (grains, parasites, saleté), en C++ pur
- `PluginProcessor.*` — paramètres, presets, sauvegarde de l'état dans le projet Cubase
- `PluginEditor.*` — interface (noir anthracite + fil orange) avec affichage animé des grains
