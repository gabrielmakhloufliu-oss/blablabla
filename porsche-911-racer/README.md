# 911 Circuit Sprint

Course automobile 3D dans le navigateur, au volant d'une voiture inspirée de la Porsche 911
(phares ronds, capot plongeant, toit fastback, aileron), contre 4 adversaires pilotées par l'IA.

## Lancer le jeu

Le jeu est 100 % statique (HTML + JavaScript ES modules via CDN) :

```bash
npx serve .
# ou
python3 -m http.server 8000
```

Puis ouvrir http://localhost:8000 dans un navigateur compatible WebGL 2.

## Commandes

| Touche | Action |
| --- | --- |
| `Z Q S D` / `WASD` / Flèches | Accélérer, freiner, tourner |
| `C` | Changer de caméra (poursuite / rapprochée / capot) |
| `R` | Replacer la voiture sur la piste |
| `M` | Couper / activer le son moteur |

## Règles

- Course de 3 tours contre 4 IA sur un circuit fermé.
- Départ arrêté après un compte à rebours 3-2-1.
- Meilleur temps de tour enregistré en direct.
- Sortir de piste = herbe (adhérence réduite) ; les murs vous retiennent.

## Technique

- [Three.js](https://threejs.org) r160 (import map, sans build).
- Ciel physique + environnement PMREM pour les reflets carrosserie (clearcoat).
- Ombres douces PCF, tone mapping ACES, bloom sélectif, antialiasing MSAA.
- Circuit généré par spline Catmull-Rom : route, vibreurs rouge/blanc, murs, ligne de départ,
  tribune, arbres instanciés, collines lointaines.
- IA suivant la ligne de course avec vitesses cibles calculées par courbure et freinage anticipé.
- HUD : vitesse, tours, position live, chrono, meilleur tour, minimap.
