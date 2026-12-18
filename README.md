# La Dernière Route 3D

Jeu d'aventure 3D en monde ouvert (WebGL/Three.js), contenu dans un seul fichier HTML : `jeu-3d.html`.

## Le jeu

Les Terres Mutées sont envahies de créatures. Votre 4x4 est votre meilleure arme :

- **Grand monde ouvert** (1,2 × 1,2 km) : collines, forêts, lacs, montagnes enneigées, campement, Tour Noire
- **4x4 pilotable** avec physique arcade : accélération, dérapage, frein à main, phares automatiques la nuit
- **Dégâts de collision** : écrasez les monstres à pleine vitesse, percutez les nids, mais attention aux arbres et rochers — le 4x4 a sa propre barre de vie, explose, et est remplacé au camp
- **Armes à feu** : quatre armes avec munitions, rechargement, recul, tracers et flash de bouche
- **Améliorations d’armes** : gagnez des points en combat et appuyez sur **U** pour renforcer l’arme actuelle
- **Monstres avec IA** : Griffeurs, Cracheurs (projectiles) et Colosses, qui chassent le joueur ou la voiture
- **Aventure complète** : détruisez les 4 nids, puis affrontez **Gorgath**, le boss de la Tour Noire
- **Ramassages** : munitions et kits de santé lâchés par les monstres

## Graphismes

- Matériaux PBR (metalness/roughness), tone mapping ACES cinématique
- Bloom (post-traitement UnrealBloom, avec repli automatique s'il ne charge pas)
- Ombres douces dynamiques, cycle jour/nuit complet (ciel shader, soleil, lune, étoiles, nuages)
- Particules : sang, étincelles, fumée, explosions, feu de camp
- Cycle météo avec pluie dynamique et densité de brouillard adaptative

## Jouer

Ouvrir `jeu-3d.html` dans un navigateur (connexion internet requise pour la bibliothèque Three.js).

Commandes : **ZQSD / WASD** conduire ou marcher · **Souris** viser · **Clic** tirer · **E** monter/descendre du 4x4 · **R** recharger · **U** améliorer l’arme actuelle · **1-4** changer d’arme · **Maj** courir · **Espace** frein à main · **M** son
