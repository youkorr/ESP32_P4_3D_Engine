# Solar Wake 0.3.0

Jeu de course 3D expérimental pour ESP32-P4. Cette application utilise le SDK public du Launcher v0.47.0 et le moteur e3d de Gil Tal (licence MIT fournie). Elle fonctionne sans composant réseau et sans modification du firmware.

## Un seul essai par carte

1. Décompresser l'archive et copier le dossier `apps/solarwake` dans le dossier `apps` de la carte SD. Si Solar Wake 0.2 est déjà installé, remplacer uniquement `apps/solarwake/solarwake.papp`.
2. Vérifier la mention **V0.3** en haut à gauche, puis toucher **TEST** ou appuyer sur **X**. Conserver les périphériques et réglages habituels de la carte.
3. Laisser défiler les douze passages sans ouvrir le menu du Launcher. En C et F, le message **RENDERING OFFSCREEN** reste affiché pendant chaque série. C'est normal, les images de ces séries restent en mémoire.
4. Photographier le tableau final complet. Relever le modèle de carte et la version du firmware. Aucun journal série nécessaire pour comparer les six modes.
5. Le bouton **A PLAY** indique la lettre du mode retenu pour la partie suivante. Ce choix reste en mémoire jusqu'au prochain test ou à la fermeture de l'application.

## Lire les résultats

| Ligne | Calcul de l'image | Présentation |
|---|---|---|
| A BASE | Rendu de référence, couleurs interpolées | Deux tampons |
| B FAST | Optimisation des couleurs uniformes de la version 0.2 | Deux tampons |
| C RAW2 | Identique à B | Hors écran |
| D GEO | B avec anneaux indexés et traitement accéléré des triangles sans éclairage | Deux tampons |
| E V0.3 | D avec rendu des bandes optimisé | Deux tampons |
| F RAW3 | Identique à E | Hors écran |

**Comparer B et E** pour connaître le gain en jeu de cette version. **Comparer C et F** pour connaître le gain sans présentation. Les FPS hors écran incluent la boucle, les entrées et le texte. Les temps GEO et RAST isolent le rendu 3D. D permet de séparer l'effet de la géométrie de celui du traitement des bandes. Dans cette version, D remplace l'essai à un tampon de la 0.2.

- **DISPLAY** mesure le débit de présentation sans scène 3D sur 48 images après 8 images de préparation. **SDK** est la fréquence annoncée par le Launcher. Le test ne mesure pas directement la fréquence physique de la dalle.
- **FPS** correspond au débit de la boucle pendant les séquences chronométrées. **GEO** et **RAST** indiquent les moyennes en microsecondes. **P95** est le 95e centile du temps GEO + RAST.
- **SHOW** indique le temps moyen dans l'appel de présentation, y compris l'attente éventuelle de l'image précédente. Les tirets indiquent l'absence de présentation.
- **SLOW** compte les itérations dont le temps entre le début de la boucle et le retour de la présentation (ou la fin du dessin hors écran) dépasse 1,5 fois la période estimée par DISPLAY. Cet indicateur ne compte pas les rafraîchissements physiques manqués.
- **DMA** est le minimum observé de mémoire DMA interne disponible en Kio. **TILE EXT** indique combien de tampons de travail résident en PSRAM.
- **BG / TRI / COPY** détaillent les moyennes des temps cumulés des fils de rendu pour le fond et les effacements, les primitives et la copie finale. Ces temps en µs se chevauchent sur deux cœurs et leur somme peut dépasser RAST.
- **33/33 MATCH** compare les empreintes des trois scènes de préparation, avant le texte, au premier passage. Si une empreinte diffère, le jeu conserve A par prudence. Photographier aussi les éventuels écarts.

Les modes actifs à l'écran parcourent exactement les mêmes 180 poses, à 640 × 360. L'ordre est A, B, C, D, E, F puis F, E, D, C, B, A. Chaque passage comporte trois séries de 60 images mesurées après six images de préparation chacune. Cela représente 360 images par mode, dont aucune image de préparation. Les deux versions hors écran ne peuvent pas être sélectionnées pour jouer. La sélection démarre sur B et retient un autre mode affiché si le temps total diminue de plus de 1 %, ou si le nombre d'itérations lentes baisse sans augmenter le temps total. Ce choix ne vaut que pour ce parcours.

## Jeu

Traverser les 24 portes. Les anneaux dorés augmentent le score. Les obstacles rouges coûtent une vie. Maintenir le doigt dans le tiers gauche ou droit pour changer de voie, puis relâcher pour revenir au centre. La croix et le stick gauche fonctionnent aussi. Toucher le bandeau du haut ou appuyer sur Y pour masquer les mesures. BACK ou B revient au menu. EXIT ou B depuis le menu ferme le jeu.

En partie, le jeu adapte la scène entre 640 × 360, 544 × 306 et 448 × 252. Le texte reste à 640 × 360. Le budget de rendu vise 90 % de l'intervalle de présentation estimé, avec une cible plafonnée à 60 images par seconde. En dehors de la plage de 30 à 60,5 images par seconde, le jeu utilise la fréquence annoncée par le SDK. Le test reste à résolution fixe.

## Implémentation et vérification

Les anneaux conservent 160 triangles avec 123 sommets au lieu de 320. Les deux options de rendu sont désactivées par défaut dans e3d. La première accélère les faces projetées à couleur uniforme sans éclairage, sur les deux faces, et écarte les triangles strictement entre deux centres de colonnes. La seconde simplifie les lignes à profondeur constante, évite l'effacement du masque en l'absence d'ombre et copie directement les bandes de fond vides lorsque la résolution et le pas le permettent. Cette copie utilise le code SIMD existant si les adresses et la longueur sont compatibles.

Avec ESP-IDF 5.5.6 et `PAPP_LAUNCHER` défini sur le chemin absolu du dépôt Launcher à la révision `41c05b61c2189ee5ba5e1f8f87895a583463d295`, exécuter depuis la racine du moteur les commandes suivantes.

```sh
make -f game/solarwake/Makefile check
python game/solarwake/build.py
```

Le test PC compare 1 620 paires RGB565 sur des lignes mémoire rembourrées et 181 paires sur des lignes contiguës, dont un ciel sans objets. Il simule aussi la boucle complète et les sorties en cas d'erreur. Ses valeurs de temps ne représentent aucune carte. La sortie se trouve dans `build/solarwake/`. L'argument `bench` exécute la séquence, écrit les résultats et quitte. Ajouter `single` pour imposer un seul fil de rendu.
