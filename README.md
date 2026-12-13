# MSDP

**MSDP** is ON6DP's version of [MSHV](https://github.com/LZ2HV/MSHV), the amateur radio software by Christo LZ2HV
(MSK144, FT8, FT4, FT2, Q65, JT65, …). MSHV, its code and its copyright remain LZ2HV's; MSDP is distributed
under the same licence, the GNU GPL v3 (see `COPYING.txt`). MSDP carries on MSHV's version numbers from 2.76.8;
its number goes up with every change published.

Downloads: see [Releases](https://github.com/on6dp/MSDP/releases) (Windows 10/11, 64-bit).

## What MSDP changes

- **Waterfall with the definition of JTDX** (vertical display, FT8/FT4 and the other modes that use it):
  each line is a 16384-point FFT of the most recent audio (0.73 Hz bins) under a sliding Gaussian window,
  instead of one FFT per new block of samples; the noise floor is flattened and the palette covers the
  25 dB above it, as JTDX does. The waterfall has 2340 columns (about 1.4 Hz each over 3200 Hz, as JTDX
  at 2 bins per pixel) instead of 780 stretched to the window: widen the window to see them. The display
  speed, offset, contrast and palettes of MSHV keep working as before.
- **JTDX colours**: the default palette is the Default palette of JTDX (blue background, yellow then red signals).
  MSHV's own default is still in the Palette menu ("MSHV Default Color"), with all the others.
- **Contest score sent live to the Contest Online ScoreBoard** (File menu → Contest scoreboard…), without a
  contest logger. Scored by MSDP: WW Digi, FT4 DX, FT8 DX, FT Challenge, ARRL International Digital, CQ WW VHF.
  The other contests of MSHV's list set their ID, with points per QSO and DXCC / locator multipliers to adjust.
- **SWISSLOG Web**: every logged QSO is sent to SWISSLOG Web (File menu → SWISSLOG Web…, address and API key);
  a QSO made without Internet waits and goes out with the next one.
- **Callbook panel** in the bottom panel: name, address, city, country, locator, QSL manager and e-mail of the
  station in "TO RADIO", from QRZ.com (XML Data subscription); they go to SWISSLOG Web with the QSO.
- **Resizable panels**: the four panels of the bottom, the two decode lists, and the lists against the bottom
  panel are separated by handles to drag; the sizes are remembered.
- **Mouse on the waterfall as in JTDX**: left button = RX frequency, right button = TX frequency
  (MSHV's right click, RX + decode, is Ctrl + right click). Sequence controls named as in JTDX (AutoSeq, TX 00/30, TX 15/45).
- The program is named MSDP (`MSDP.exe`); the About box credits MSHV and LZ2HV.
- Automatic Windows build and installer (GitHub Actions).

MSDP still announces itself as "MSHV" to logging programs (UDP), PSK Reporter and in ADIF, for compatibility.

---

# MSDP (français)

**MSDP** est la version d'ON6DP de [MSHV](https://github.com/LZ2HV/MSHV), le logiciel radioamateur de Christo LZ2HV
(MSK144, FT8, FT4, FT2, Q65, JT65, …). MSHV, son code et son copyright restent ceux de LZ2HV ; MSDP est distribué
sous la même licence, la GNU GPL v3 (voir `COPYING.txt`). MSDP poursuit la numérotation de MSHV à partir de la 2.76.8 ;
son numéro augmente à chaque modification publiée.

Téléchargements : voir [Releases](https://github.com/on6dp/MSDP/releases) (Windows 10/11, 64 bits).

## Ce que MSDP change

- **Waterfall avec la définition de celui de JTDX** (affichage vertical, FT8/FT4 et les autres modes qui l'utilisent) :
  chaque ligne est une FFT de 16384 points du son le plus récent (cases de 0,73 Hz) sous une fenêtre gaussienne
  glissante, au lieu d'une FFT par nouveau bloc d'échantillons ; le plancher de bruit est aplani et la palette
  couvre les 25 dB au-dessus, comme JTDX. Le waterfall a 2340 colonnes (environ 1,4 Hz chacune sur 3200 Hz,
  comme JTDX à 2 cases par pixel) au lieu de 780 étirées à la largeur de la fenêtre : élargissez la fenêtre
  pour les voir. La vitesse d'affichage, le décalage, le contraste et les palettes de MSHV fonctionnent comme avant.
- **Couleurs de JTDX** : la palette par défaut est la palette Default de JTDX (fond bleu, signaux jaunes puis rouges).
  Celle de MSHV reste dans le menu Palette (« MSHV Default Color »), avec toutes les autres.
- **Score de contest envoyé en direct au Contest Online ScoreBoard** (menu Fichier → Score Board de contest…), sans
  logiciel de contest. Calculés par MSDP : WW Digi, FT4 DX, FT8 DX, FT Challenge, ARRL International Digital, CQ WW VHF.
  Les autres contests de la liste de MSHV règlent leur identifiant, avec points par QSO et multiplicateurs DXCC / locator à ajuster.
- **SWISSLOG Web** : chaque QSO enregistré est envoyé à SWISSLOG Web (menu Fichier → SWISSLOG Web…, adresse et clé API) ;
  un QSO fait sans Internet attend et part avec le suivant.
- **Panneau CallBook** dans le panneau du bas : nom, adresse, localité, pays, locator, QSL manager et e-mail de la
  station dans « TO RADIO », depuis QRZ.com (abonnement XML Data) ; ils partent vers SWISSLOG Web avec le QSO.
- **Panneaux redimensionnables** : les quatre panneaux du bas, les deux listes de décodage, et les listes par rapport
  au panneau du bas sont séparés par des poignées à faire glisser ; les tailles sont mémorisées.
- **Souris sur le waterfall comme dans JTDX** : bouton gauche = fréquence RX, bouton droit = fréquence TX
  (le clic droit de MSHV, RX + décodage, devient Ctrl + clic droit). Commandes de séquence nommées comme dans JTDX (AutoSeq, TX 00/30, TX 15/45).
- Le programme s'appelle MSDP (`MSDP.exe`) ; la fenêtre « À propos » crédite MSHV et LZ2HV.
- Compilation et installeur Windows automatiques (GitHub Actions).

MSDP s'annonce encore comme « MSHV » vers les logiciels de log (UDP), PSK Reporter et dans l'ADIF, par compatibilité.
