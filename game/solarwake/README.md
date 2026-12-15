# Solar Wake 0.1.0

Un jeu 3D expérimental pour le Launcher ESP32-P4 v0.47.0, basé sur e3d de Gil Tal (licence MIT fournie). Un seul fichier PAPP utilise le SDK public. Le Launcher gère l'orientation et l'adaptation à l'écran.

## Installation et jeu

Copier le dossier `apps/solarwake` de l'archive dans le dossier `apps` de la carte SD. Le chemin final est `apps/solarwake/solarwake.papp`. Conserver les autres jeux. Ouvrir Solar Wake depuis le Launcher.

- **PLAY ou A** démarre une course de 24 portes. Passer dans les anneaux dorés pour cumuler les points. Une collision avec une barrière rouge coûte une des trois vies.
- Maintenir le doigt dans le tiers gauche ou droit pour changer de voie, puis relâcher pour revenir au centre. La croix et le stick gauche fonctionnent aussi.
- Toucher le bandeau du haut ou appuyer sur Y pour masquer ou afficher les mesures. BACK ou B revient au menu. EXIT ou B depuis le menu ferme le jeu.

En partie, le jeu vise un temps de rendu de 90 % de la période d'affichage, avec une cible plafonnée à 60 Hz. Il adapte la scène entre 640 × 360, 544 × 306 et 448 × 252. Le texte reste à 640 × 360. L'application demande un second fil de rendu si la mémoire DMA disponible atteint 64 Kio. Le moteur peut rester sur un seul fil.

## Mesurer un seul changement

Choisir **A/B TEST ou X**, puis laisser défiler les quatre passages A, B, B, A. La résolution est bloquée à 640 × 360. Chaque passage rejoue 180 images réparties sur trois densités de décor, après 18 images de préparation exclues de la mesure. Chaque mode totalise 360 images.

- **A** utilise le rendu habituel d'e3d.
- **B** réutilise la boucle de couleur uniforme sur les triangles sans éclairage, sans tramage, hors sols spéciaux et fil de fer. La verrière éclairée garde son dégradé. Géométrie, profondeur, résolution, gestion de la mémoire et scène restent communes aux deux modes. La comparaison ne mesure ni le changement de résolution ni les ajustements mémoire.

Prendre une photo du résultat sur chaque carte et noter la version du Launcher et les périphériques Bluetooth branchés. Pour comparer deux essais, conserver les mêmes périphériques. Refaire le test si **IMAGE CHECK** indique moins de 9/9. Cette vérification compare les empreintes de trois scènes avant le texte à celles du premier passage. Elle peut aussi révéler un problème d'ordre de dessin entre les deux cœurs.

| Indication | Lecture |
|---|---|
| FPS | Débit de la boucle, affichage compris |
| GEO et RASTER | Temps moyens de géométrie et de rastérisation en µs |
| P95 | 95e centile du temps de rendu GEO + RASTER en µs |
| SHOW | Temps moyen dans l'appel de présentation en µs, attente comprise |
| DMA | Minimum observé de mémoire DMA interne libre, en Kio |
| P4 REV, T, TILE EXT | Révision du processeur, fils de rendu utilisés et nombre de tampons de travail en PSRAM |

Un gain dans RASTER ou P95 peut être masqué dans les FPS par la synchronisation avec l'écran. Ne pas conclure à un gain sur la carte en se basant sur le test PC.

## Compilation

Depuis la racine du dépôt avec le SDK du Launcher v0.47.0 à la révision `41c05b61c2189ee5ba5e1f8f87895a583463d295`, définir `PAPP_LAUNCHER` sur le chemin absolu de son dépôt puis exécuter les commandes suivantes dans l'environnement ESP-IDF 5.5.6.

```sh
make -f game/solarwake/Makefile check
python game/solarwake/build.py
```

Le test PC compare 540 paires d'images RGB565 avec une ligne mémoire plus large que l'image. Il simule aussi une erreur de présentation pour vérifier la fermeture. Les valeurs du simulateur ne représentent aucune carte. La sortie P4 se trouve dans `build/solarwake/`. L'argument `bench` exécute la séquence, écrit le résultat dans le journal puis quitte. Ajouter `single` pour forcer un seul fil de rendu.
