<p align="center"><img src="docs/img/icon.png" width="140" alt="SunMaster Match"></p>
<p align="center"><a href="README.md">English</a> · <b>Français</b> · <a href="README.es.md">Español</a></p>

<h1 align="center">SunMaster Match</h1>
<p align="center"><b>Plugin de mastering par référence</b><br>
Choisissez un morceau de référence et façonnez votre mix sur la même signature de fréquences.</p>

<p align="center">
<a href="https://github.com/ofafian/sun-master/releases/latest"><b>⬇ Télécharger : Windows, Mac et Linux</b></a> ·
<a href="https://github.com/ofafian/sun-master/releases">Toutes les versions</a>
</p>

![SunMaster Match](docs/img/01-overview.png)

## Qu'est-ce que c'est

SunMaster Match est un plugin de mastering (VST3, AU et application autonome) pour Windows, Mac et Linux. Il mesure le spectre moyen d'un morceau que vous aimez, écoute votre mix et construit l'égaliseur qui comble l'écart.

- **Correspondance de référence** : chargez un MP3, WAV, FLAC, OGG ou AIFF (M4A/AAC sur Mac et Windows) et récupérez son équilibre de fréquences.
- **Faire écouter votre mix** : appuyez sur Learn, jouez le passage le plus fort de votre morceau et le plugin capture son spectre.
- **Le voir avant de l'entendre** : spectre en direct, votre projet, la référence, le résultat prévu et un **score de ressemblance**.
- **Équilibre tonal** : sept zones, de Sub à Air, montrent de combien de dB chacune bouge.
- **Phase linéaire ou minimale** : la phase linéaire préserve votre image stéréo (la latence est signalée au DAW) ; la minimale n'en ajoute aucune.
- **Vos propres bandes** : ajoutez jusqu'à huit bandes en cloche par-dessus la correspondance automatique, directement sur la courbe.
- **Limites sûres** : choisissez la part corrigée, plafonnez renfort et coupe et fixez la plage de fréquences. La correspondance ne change jamais le niveau global.
- **A/B en un clic** : l'interrupteur MATCH désactive tout en gardant la latence constante.
- Tout est enregistré avec votre projet : la signature de la référence, le spectre appris et vos bandes.

## Installer

Téléchargez la dernière version depuis la page **[Releases](https://github.com/ofafian/sun-master/releases/latest)** (aucun compte GitHub nécessaire) :

| Système | Fichier | Comment l'installer |
|---|---|---|
| **Windows** | `SunMaster-Match-…-windows-x64.zip` | Copiez le dossier `SunMaster Match.vst3` dans `C:\Program Files\Common Files\VST3`, puis relancez la détection des plugins dans votre DAW. L'application autonome est `SunMaster Match.exe`. |
| **Mac** | `SunMaster-Match-…-macos-universal.dmg` | Glissez le `.vst3` dans `/Library/Audio/Plug-Ins/VST3` et le `.component` dans `/Library/Audio/Plug-Ins/Components`. La première fois : clic droit → **Ouvrir** (la version n'est pas encore notarisée par Apple). |
| **Linux** | `SunMaster-Match-…-linux-x64.zip` | Copiez `SunMaster Match.vst3` dans `~/.vst3`, puis relancez la détection des plugins dans votre DAW. L'application autonome nécessite ALSA ou JACK. |

Chaque téléchargement contient un `INSTALL.txt`. L'AAX pour Pro Tools n'est pas inclus : compilez-le depuis les sources avec le SDK Avid (voir plus bas).

## Premiers pas

### 1. Chargez une référence
Glissez un fichier audio sur la fenêtre, ou cliquez sur la boîte **REFERENCE**. Le plugin l'analyse en quelques secondes.

![Déposer une référence](docs/img/02-drop-reference.png)

### 2. Faites écouter votre mix
Placez le plugin sur le bus master et appuyez sur **Learn**. Jouez le passage le plus fort et le plus représentatif de votre morceau : 20 à 30 secondes suffisent. La barre sous le bouton se remplit au fil de l'analyse. **Reset** repart de zéro.

![Référence chargée, en attente de Learn](docs/img/03-reference-loaded.png)

### 3. Lisez le résultat
- Le **cyan** est votre projet, l'**ambre** la référence et la **ligne en pointillés** l'endroit où votre mix arrive après l'égalisation. Le **score** montre la proximité des formes, avant et après.
- Survolez le graphique pour lire la fréquence et le niveau de chaque courbe. La molette change l'échelle verticale.
- Sept tuiles montrent la correction par zone :

![Équilibre tonal](docs/img/06-balance.png)

### 4. Réglez la correspondance

![Commandes](docs/img/07-controls.png)

| Commande | Rôle |
|---|---|
| **Amount** | Part de l'écart qui est corrigée, 0–100 %. |
| **Smoothing** | Lisse la courbe de correction, de 0,05 à 1 octave. Plus lisse sonne plus musical. |
| **Max boost / Max cut** | Plafonne la correction, 0–18 dB chacun. Les repères en pointillés du panneau EQ montrent les plafonds. |
| **Low / High limit** | Plage de fréquences où la correspondance s'applique. Glissez les lignes ambre du spectre ou tournez les boutons. Les MP3 sont souvent coupés vers 16 kHz : baissez le High limit. |
| **Gain** | Gain de sortie, ±12 dB. |
| **Phase** | **Linear** : sans distorsion de phase, environ 46 ms de latence à 44,1 kHz, signalée à l'hôte. **Minimum** : latence nulle. |
| **MATCH** | Active et désactive tout le plugin pour comparer. |

### 5. Ajoutez vos propres bandes
Le panneau **EQ CURVE** montre uniquement la correction, sur sa propre échelle en dB et alignée avec le spectre au-dessus. Vous pouvez la modifier :

- **Double-clic** sur un endroit vide : ajoute une bande en cloche (jusqu'à huit).
- **Glisser** une bande : la déplace en fréquence et en gain (±12 dB).
- **Molette** sur une bande : l'élargit ou la rétrécit.
- **Double-clic** sur une bande : la supprime. **Clear edits** les supprime toutes.

La ligne grise en pointillés est la correspondance automatique sans vos bandes.

![Bandes manuelles](docs/img/04-manual-bands.png)

La fenêtre est redimensionnable :

![Petite fenêtre](docs/img/05-small-window.png)

## FAQ

**J'ai chargé une référence et rien ne change.** Le plugin a besoin des deux côtés : une référence et votre projet. Appuyez sur **Learn** et jouez votre morceau. Vérifiez que **MATCH** est activé.

**Les aigus sonnent ternes après une correspondance avec un MP3.** Les MP3 sont souvent coupés vers 16 kHz, donc le plugin essaie de couper aussi les vôtres. Baissez **High limit** à environ 15 kHz.

**Est-ce que ça change le volume ?** Non : la correction est normalisée en niveau. Utilisez **Gain** pour compenser.

**Pourquoi mon DAW signale-t-il de la latence ?** La phase linéaire en a besoin (2048 échantillons). Passez **Phase** sur Minimum pour une latence nulle.

**Mac dit que le plugin ne peut pas être ouvert.** La version n'est pas encore notarisée. Clic droit sur l'app puis **Ouvrir**, ou lancez `xattr -dr com.apple.quarantine` sur les fichiers du plugin.

**Fonctionne-t-il en AAX (Pro Tools) ?** Pas dans les téléchargements. Vous pouvez le compiler depuis les sources avec le SDK AAX d'Avid et `-DAAX_SDK_PATH=…` ; vérifiez les conditions du SDK et signez avec PACE.

## Compiler depuis les sources

Il faut CMake 3.22 ou plus et un compilateur C++17. JUCE 8 est téléchargé automatiquement.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build     # tests du DSP et test d'intégration du plugin complet
```

Sous Linux, installez : `libasound2-dev libfreetype-dev libfontconfig1-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxext-dev libgl1-mesa-dev`.

- Uniquement le DSP et ses tests : `-DSUNMASTER_BUILD_PLUGIN=OFF`.
- AAX : `-DAAX_SDK_PATH=/chemin/vers/AAX_SDK`.
- Captures sans DAW : `build/sunmaster_render_ui_artefacts/Release/sunmaster_render_ui <dossier> [échelle]`.

Le DSP est dans `Source/Core` et ne dépend pas de JUCE ; la coque du plugin et l'interface sont dans `Source/Plugin`.

## Versions et site web

`site/` est la page du produit (en anglais par défaut, aussi en Français et Español). Pousser une étiquette publie tout :

```bash
git tag v1.0.0 && git push origin v1.0.0
```

GitHub Actions compile et teste alors sur Windows, macOS (universel) et Linux, empaquette les téléchargements (`packaging/package.sh`), crée la *release* GitHub et déploie la page sur Netlify avec les liens de cette version. Les modifications de `site/` sur `main` redéploient la page sans nouvelle version (`.github/workflows/site.yml`) ; `scripts/build-site.sh` génère `dist-site/` et `sunmaster-site.zip` en local, prêts à glisser sur Netlify.

Configuration initiale : créez un site Netlify et ajoutez les secrets du dépôt `NETLIFY_AUTH_TOKEN` et `NETLIFY_SITE_ID`. Sans eux, l'étape de déploiement est ignorée.

## Licence

SunMaster Match est un logiciel libre sous **GNU AGPL v3 ou ultérieure** (voir `LICENSE` et `NOTICE`). Vous pouvez l'utiliser, l'étudier, le modifier et le redistribuer gratuitement. Si vous distribuez une version modifiée, vous devez offrir son code source sous la même licence.

Il est construit avec [JUCE](https://juce.com), utilisé sous sa licence AGPLv3, c'est pourquoi tout le plugin est AGPLv3. Une version fermée nécessiterait une licence commerciale JUCE.
