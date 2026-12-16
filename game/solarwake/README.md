# Solar Wake 0.2.0

Un jeu 3D expérimental pour le Launcher ESP32-P4 v0.47.0, basé sur e3d de Gil Tal (licence MIT fournie). Un seul fichier PAPP utilise le SDK public. Le Launcher gère l'orientation et l'adaptation à l'écran.

## Installation et jeu

Copier le dossier `apps/solarwake` de l'archive dans le dossier `apps` de la carte SD. Pour remplacer la version 0.1, seul `apps/solarwake/solarwake.papp` change. Ouvrir Solar Wake et vérifier la mention V0.2 en haut à gauche. Aucun changement de firmware ni composant réseau requis.

- **PLAY ou A** démarre une course de 24 portes. Passer dans les anneaux dorés pour cumuler les points. Une collision avec une barrière rouge coûte une des trois vies.
- Maintenir le doigt dans le tiers gauche ou droit pour changer de voie, puis relâcher pour revenir au centre. La croix et le stick gauche fonctionnent aussi.
- Toucher le bandeau du haut ou appuyer sur Y pour masquer ou afficher les mesures. BACK ou B revient au menu. EXIT ou B depuis le menu ferme le jeu.

Avant chaque partie ou test, **DISPLAY TEST** mesure le débit de présentation sans scène 3D pendant 48 images, après 8 images de préparation. **DISPLAY ONLY** indique ce débit en images par seconde. Il inclut les appels au Launcher, la rotation et la mise à l'échelle éventuelles. Il ne mesure pas directement la fréquence physique de la dalle. **SDK** correspond à la fréquence déclarée par le Launcher.

En partie, le jeu réserve 90 % de l'intervalle mesuré au rendu 3D. Si le débit sort de la plage de 30 à 60,5 images par seconde, il reprend la fréquence annoncée par le SDK, avec une cible plafonnée à 60. Il adapte la scène entre 640 × 360, 544 × 306 et 448 × 252. Le texte reste à 640 × 360. Le moteur demande un second fil de rendu à partir de 64 Kio de mémoire DMA libre et peut fonctionner sur un seul fil.

## Tester le moteur et l'affichage

Choisir **TEST ou X**. Laisser défiler A, B, C, D, D, C, B, A sans ouvrir le menu du Launcher. La résolution reste fixée à 640 × 360. Chaque passage rejoue trois niveaux de densité du décor avec, pour chacun, 6 images de préparation puis 60 images mesurées. Chaque mode totalise 360 images. La répartition des images de préparation et le chronométrage ont changé depuis la 0.1. Comparer les lignes du même essai.

| Mode | Rendu | Présentation |
|---|---|---|
| A BASE | Couleurs interpolées comme dans e3d standard | Deux tampons |
| B FAST | Couleur uniforme pour les triangles éligibles | Deux tampons |
| C RAW | Identique à B | Aucune présentation pendant les mesures |
| D SYNC | Identique à B | Un seul tampon, présentation synchrone |

**A et B** isolent la seule optimisation de couleur, hors tramage, sols spéciaux et fil de fer. L'éclairage de la verrière et le test de profondeur restent identiques. Les ajustements mémoire du moteur sont communs aux quatre modes.

**B et C** montrent le coût global de la présentation. En C, l'écran reste sur le message « RENDERING OFFSCREEN » le temps de calculer chaque série de 60 images. Le jeu continue de lire les commandes, de dessiner la scène et le texte dans le tampon libre. Le chiffre de C est un débit de calcul, sans envoi de ces images à l'écran.

**B et D** testent le bénéfice du double tampon. Avec deux tampons, le Launcher 0.47.0 peut préparer l'affichage d'une image pendant le rendu de la suivante si sa tâche de présentation a démarré. Avec un seul tampon, le jeu attend le retour de la présentation. Les changements de surface sont exclus des mesures.

Photographier le tableau final sur chaque carte et noter la version du Launcher et les périphériques branchés. **21/21 MATCH** vérifie les empreintes de trois scènes avant le texte sur les sept passages suivant A. Si le score est inférieur à 21, conserver la photo et recommencer avant de conclure.

| Indication | Lecture |
|---|---|
| FPS | Débit de la boucle, avec présentation sauf en C |
| GEO et RASTER | Temps moyens de géométrie et de rastérisation en µs |
| P95 | 95e centile du temps de rendu GEO + RASTER en µs |
| SHOW | Temps moyen dans l'appel de présentation en µs, attente comprise. En mode asynchrone, il peut inclure l'attente de l'image précédente. En C, le tiret indique l'absence d'appel |
| DMA | Minimum observé de mémoire DMA interne libre, en Kio |
| P4 REV, T, TILE EXT | Révision du processeur, fils de rendu utilisés et nombre de tampons de travail en PSRAM |

Un gain dans RASTER ou P95 peut être masqué dans les FPS par la synchronisation avec l'écran. Ne pas conclure à un gain sur la carte en se basant sur le test PC.

## Compilation

Depuis la racine du dépôt avec le SDK du Launcher v0.47.0 à la révision `41c05b61c2189ee5ba5e1f8f87895a583463d295`, définir `PAPP_LAUNCHER` sur le chemin absolu de son dépôt puis exécuter les commandes suivantes dans l'environnement ESP-IDF 5.5.6.

```sh
make -f game/solarwake/Makefile check
python game/solarwake/build.py
```

Le test PC compare 540 paires d'images RGB565 et simule la boucle complète, les deux configurations de tampons, une annulation, un échec d'allocation et une erreur de présentation. Les valeurs du simulateur ne représentent aucune carte. La sortie P4 se trouve dans `build/solarwake/`. L'argument `bench` exécute la séquence, écrit le résultat dans le journal puis quitte. Le journal fournit aussi le temps d'acquisition du tampon et les temps CPU cumulés de dessin des triangles et de copie. Ajouter `single` pour forcer un seul fil de rendu.
