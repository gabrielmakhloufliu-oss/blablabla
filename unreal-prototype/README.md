# La Dernière Route — prototype Unreal Engine 5

Ce dossier contient une base de prototype C++ pour Unreal Engine 5. Il ne s'agit pas d'un jeu AAA complet : les environnements utilisent les formes simples fournies avec Unreal Engine.

## Contenu du prototype

- Personnage en vue à la troisième personne avec caméra.
- Environnement avec sol, rochers, arbres, campement et Tour Noire.
- Trois armes fictives : Carabine, Fusil a pompe et Pistolet.
- Munitions, rechargement, cadence de tir et dégâts par trace de collision.
- Quatre nids à detruire, puis le boss Gorgath.
- Points d'amelioration gagnés en detruisant les nids et le boss.
- Amélioration des armes avec la touche U, jusqu'à trois niveaux par arme.
- HUD simple avec l'arme, les munitions, les points et l'objectif.

## Ouvrir le projet

1. Installez Unreal Engine 5.3 ou supérieur avec les outils de compilation C++.
2. Ouvrez `LastRoadUnreal.uproject`.
3. Acceptez de générer les fichiers de projet si Unreal le demande, puis compilez le module éditeur.
4. Dans l'éditeur, créez un niveau vide et enregistrez-le comme `Content/LastRoadMap.umap`.
5. Ouvrez `Project Settings > Maps & Modes` et définissez `Game Default Map` sur `/Game/LastRoadMap.LastRoadMap`.
6. Vérifiez que `Default GameMode` est `/Script/LastRoadUnreal.LastRoadGameMode`. Il est déjà renseigné dans `Config/DefaultEngine.ini`.
7. Lancez le niveau avec le bouton Play.

Le GameMode spawn automatiquement l'environnement, le système de mission et les cibles.

## Contrôles

- ZQSD ou WASD : déplacement.
- Souris : caméra.
- Espace : saut.
- Clic gauche : tirer.
- R : recharger.
- 1, 2, 3 : changer d'arme.
- U : améliorer l'arme actuelle avec un point d'amélioration.

## Structure

- `Source/LastRoadUnreal/Public` : déclarations des classes.
- `Source/LastRoadUnreal/Private` : implémentation C++.
- `Config` : mode de jeu par défaut et mappings d'entrées.
- `Content` : emplacement du niveau et des assets.

## Limites

- Graphismes de prototype avec formes Unreal, sans assets AAA.
- Pas d'ennemis mobiles, de sauvegarde, de multijoueur ou de système de crafting.
- La compilation et le lancement doivent être effectués dans Unreal Engine.
