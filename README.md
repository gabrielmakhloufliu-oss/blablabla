# AyWorld - Claude Edition

Projet Unreal Engine 5.8.3 reproduit à partir de [Aywen1/ia-unreal-engine](https://github.com/Aywen1/ia-unreal-engine), version **Claude Edition**.

Le gameplay, les graphismes, les cartes et les systèmes de jeu sont conservés. Seules les références de configuration invalides ont été corrigées.

## Contenu

- `AyWorld.uproject`
- `Config/`
- `Source/`
- `Scripts/fetch_claude_assets.sh`

Les assets `Content/` ne sont pas versionnés, comme dans le dépôt d’origine. Pour récupérer exactement les assets Claude, exécute :

```bash
./Scripts/fetch_claude_assets.sh
```

Le script télécharge les quatre archives de la release [`claude-v1`](https://github.com/Aywen1/ia-unreal-engine/releases/tag/claude-v1) et les extrait à la racine du projet. Il nécessite `gh` et `unzip`.

## Ouvrir le projet

1. Installer Unreal Engine 5.8.3 et Visual Studio 2022 avec le workload C++.
2. Exécuter `./Scripts/fetch_claude_assets.sh`.
3. Ouvrir `AyWorld.uproject` et compiler les modules `AyWorld` et `AyWorldEditor`.
4. Ouvrir la carte `L_World` et lancer le jeu.

## Corrections apportées

- `Config/DefaultEditor.ini` pointe désormais vers `/Game/Maps/L_World.L_World` au lieu d’une carte inexistante.
- `Config/DefaultEngine.ini` ne contient plus la ligne `DefaultGraphicsRHI` en double.
- La section editor-only `AndroidFileServer` a été omise afin de ne pas dupliquer son token de sécurité ; elle ne concerne pas le gameplay.

## Avertissements

Le code et les assets sont fournis « tels quels », sans garantie. Le projet d’origine signale des bugs, des crashs possibles et des problèmes d’optimisation.

Les assets peuvent être soumis aux licences de Meshy AI, Higgsfield, Epic Games, Poly Haven, Quixel/Fab ou d’autres sources tierces. Leur réutilisation en dehors de ce projet est sous la responsabilité de l’utilisateur. Consultez le [dépôt d’origine](https://github.com/Aywen1/ia-unreal-engine) pour les avertissements et droits complets.
