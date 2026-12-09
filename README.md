<p align="center">
  <img src="preview.png" alt="LetterGlItCh — salvaschermo a lettere neon" width="900">
</p>

<h1 align="center">LetterGlItCh</h1>

<p align="center">
  <b>Salvaschermo per Linux/X11 con lettere e simboli che glitchano tra colori neon.</b><br>
  Ispirato all'effetto <i>LetterGlitch</i> di <a href="https://tpoe.dev/">tpoe.dev</a>.<br>
  Funziona con <b>xscreensaver</b>, <b>xfce4-screensaver</b>, su root window o come finestra di anteprima.
</p>

<p align="center">
  <a href="https://github.com/buzzqw/LetterGlItCh/releases/latest"><img src="https://img.shields.io/github/v/release/buzzqw/LetterGlItCh?label=release" alt="Ultima release"></a>
  <a href="https://github.com/buzzqw/LetterGlItCh/actions/workflows/release.yml"><img src="https://github.com/buzzqw/LetterGlItCh/actions/workflows/release.yml/badge.svg" alt="Build status"></a>
  <img src="https://img.shields.io/badge/license-MIT-blue" alt="Licenza MIT">
  <img src="https://img.shields.io/badge/Linux-X11-1793D1?logo=linux&logoColor=white" alt="Linux X11">
  <a href="https://ko-fi.com/buzzqw"><img src="https://img.shields.io/badge/Ko--fi-Support%20LetterGlItCh-FF5E5B?logo=ko-fi&logoColor=white" alt="Ko-fi"></a>
  <a href="https://www.paypal.com/donate/?business=azanzani%40gmail.com&item_name=LetterGlItCh"><img src="https://img.shields.io/badge/PayPal-Donate-00457C?logo=paypal&logoColor=white" alt="PayPal"></a>
</p>

Una griglia di caratteri monospace che cambiano lettera e colore in continuazione,
con dissolvenza morbida, palette neon (ciano elettrico, teal, viola) e vignettatura
ai bordi. Non è il solito Matrix verde: la palette è brillante e satura.

Il progetto è un'implementazione indipendente in C, senza asset esterni, con
rendering veloce tramite **cairo** e **MIT-SHM**.

---

## Indice

- [Caratteristiche](#caratteristiche)
- [Requisiti](#requisiti)
- [Installazione](#installazione)
  - [Debian / Ubuntu (.deb)](#debian--ubuntu-deb)
  - [Fedora / RHEL (.rpm)](#fedora--rhel-rpm)
  - [Qualsiasi distribuzione (.run)](#qualsiasi-distribuzione-run)
  - [Dai sorgenti](#dai-sorgenti)
- [Configurazione](#configurazione)
- [Uso da riga di comando](#uso-da-riga-di-comando)
- [Disinstallazione](#disinstallazione)
- [Compilare i pacchetti](#compilare-i-pacchetti)
- [Come funziona](#come-funziona)
- [Supporta il progetto](#supporta-il-progetto)
- [Licenza](#licenza)

---

## Caratteristiche

- lettere che cambiano carattere e colore in continuazione, con dissolvenza morbida
- palette di default del sito: `#07fdd7`, `#017e6b`, `#241a38`
- vignettatura radiale ai bordi, come nel pannello originale
- alone neon opzionale (`-glow`)
- funziona con **xscreensaver**, **xfce4-screensaver**, su root window o come
  finestra di anteprima
- pannello **Settings** in `xscreensaver-settings` per regolare glow, luminosità,
  velocità, densità, dissolvenza, fps, font, palette, sfondo, caratteri e altro
- rendering veloce: cairo + X11 MIT-SHM, ridisegna solo le celle che cambiano
- nessuna dipendenza esotica: solo cairo, X11 e Xext
- un solo file C, nessun asset esterno
- licenza MIT

---

## Requisiti

- **Linux con X11** (non Wayland nativo; su Wayland serve XWayland)
- uno tra:
  - `xscreensaver` (consigliato, con pannello impostazioni completo)
  - `xfce4-screensaver`
- per i pacchetti precompilati: `glibc` ≥ 2.34
  (Debian 12+, Ubuntu 22.04+, Fedora 39+, RHEL 9+)

### Se usi il pacchetto `.deb`

```bash
sudo apt install ./letterglitch_1.3.1_amd64.deb
```

Le dipendenze (`libcairo2`, `libx11-6`, `libxext6`) vengono installate
automaticamente da `apt` se mancano.

### Se usi il pacchetto `.rpm`

```bash
sudo dnf install ./letterglitch-1.3.1-1.x86_64.rpm
```

Su RHEL/CentOS può essere necessario abilitare i repository con cairo/X11
(già presenti in un'installazione desktop standard).

### Se usi il `.run` o compili dai sorgenti

Servono compilatore e librerie di sviluppo:

| Distribuzione | Comando |
|---|---|
| Debian / Ubuntu | `sudo apt install build-essential pkg-config libcairo2-dev libx11-dev libxext-dev` |
| Fedora / RHEL | `sudo dnf install gcc make pkgconf cairo-devel libX11-devel libXext-devel` |
| Arch / Manjaro | `sudo pacman -S base-devel cairo libx11 libxext` |
| openSUSE | `sudo zypper install gcc make pkg-config cairo-devel libX11-devel libXext-devel` |

---

## Installazione

### Debian / Ubuntu (.deb)

Scarica il `.deb` dalla [pagina delle release](https://github.com/buzzqw/LetterGlItCh/releases/latest)
oppure crealo tu con `packaging/build-deb.sh`.

```bash
cd ~/Scaricati
sudo apt install ./letterglitch_1.3.1_amd64.deb
```

Il pacchetto installa:

- `/usr/lib/xscreensaver/letterglitch` (binario per xscreensaver e xfce4-screensaver)
- `/usr/bin/letterglitch` (symlink per l'uso da terminale)
- `/usr/share/xscreensaver/config/letterglitch.xml` (pannello Settings)
- `/usr/share/applications/screensavers/letterglitch.desktop` (voce nel menu)
- `/usr/share/man/man6/letterglitch.6.gz` (pagina man per il pulsante Documentazione)

### Fedora / RHEL (.rpm)

Scarica il `.rpm` dalla [pagina delle release](https://github.com/buzzqw/LetterGlItCh/releases/latest)
oppure crealo tu con `packaging/build-rpm.sh`.

```bash
cd ~/Scaricati
sudo dnf install ./letterglitch-1.3.1-1.x86_64.rpm
```

Il pacchetto installa:

- `/usr/libexec/xscreensaver/letterglitch`
- `/usr/bin/letterglitch` (symlink)
- `/usr/share/xscreensaver/config/letterglitch.xml`
- `/usr/share/applications/screensavers/letterglitch.desktop`
- `/usr/share/man/man6/letterglitch.6.gz`

### Qualsiasi distribuzione (.run)

Il `.run` è un installer autoestraente: compila il programma sulla macchina di
destinazione, quindi servono le dipendenze di compilazione indicate sopra.

```bash
chmod +x letterglitch-1.3.1.run
./letterglitch-1.3.1.run
```

Senza opzioni l'installer rileva automaticamente i salvaschermo presenti e
prepara tutti quelli supportati:

- **xscreensaver** → installa in `~/.local/bin`, aggiunge la voce in
  `~/.xscreensaver`, copia `letterglitch.xml` in
  `/usr/share/xscreensaver/config` (chiede sudo), installa la pagina man in
  `~/.local/share/man/man6` e, se manca, imposta `manualCommand` in
  `~/.Xresources` (caricato subito con `xrdb`), così il pulsante
  **Documentazione** apre il manuale e non il browser
- **xfce4-screensaver** → installa in `/usr/lib/xscreensaver` e crea la voce
  nel menu (chiede sudo)

Opzioni disponibili:

```bash
./letterglitch-1.3.1.run                 # rileva e installa per tutti
./letterglitch-1.3.1.run --system        # solo xfce4-screensaver (sudo)
./letterglitch-1.3.1.run --xscreensaver  # solo xscreensaver
./letterglitch-1.3.1.run --user          # solo ~/.local/bin
./letterglitch-1.3.1.run --uninstall     # rimuove tutto
```

### Dai sorgenti

```bash
git clone https://github.com/buzzqw/LetterGlItCh.git
cd LetterGlItCh
make
./letterglitch -preview          # finestra 960x540, q/Esc per uscire
./letterglitch -preview 1280x720 # dimensione a scelta
```

Per installare dai sorgenti usa lo stesso installer:

```bash
./install.sh                     # rileva i salvaschermo
./install.sh --xscreensaver
./install.sh --system
./install.sh --user
./install.sh --uninstall
```

Per generare il `.run` dai sorgenti:

```bash
make run
```

---

## Configurazione

### xscreensaver

Dopo l'installazione, xscreensaver rilegge la configurazione da solo. Se serve:

```bash
xscreensaver-command -restart
```

Poi apri `xscreensaver-settings`, seleziona **Letterglitch** e premi **Settings**.
Sono disponibili:

- **Bagliore neon** (glow)
- **Luminosità**
- **Intervallo glitch** (ms)
- **Densità glitch**
- **Dissolvenza** (ms)
- **Frame rate**
- **Dimensione carattere**
- **Font**
- **Palette** (`#rrggbb,#rrggbb,...`)
- **Sfondo**
- **Caratteri**
- **Vignettatura**
- **Dissolvenza colori**
- **Larghezza / altezza cella**

I valori vengono salvati da xscreensaver nella riga `programs:` di
`~/.xscreensaver`. Reinstallando, il percorso del binario viene aggiornato
senza perdere le opzioni scelte.

### xfce4-screensaver

Apri **Impostazioni → Screensaver** e scegli **Glitch di lettere**.

Per personalizzare i parametri, modifica la riga `Exec=` del file:

```
~/.local/share/applications/screensavers/letterglitch.desktop
```

Esempio:

```
Exec=/usr/lib/xscreensaver/letterglitch -fontsize 36 -glow 0.3
```

Reinstallando viene aggiornato solo il percorso del programma: le opzioni
restano.

---

## Uso da riga di comando

```bash
letterglitch -preview                 # finestra di anteprima
letterglitch -preview 1280x720        # dimensione a scelta
letterglitch -root                    # disegna sulla root window
letterglitch -window 0x123456         # disegna nella finestra X indicata
letterglitch -snapshot prova.png -size 1920x1080
```

Opzioni principali:

```
-colors LISTA       palette, es. "#07fdd7,#017e6b,#241a38"
                    (ripetere un colore lo rende più frequente)
-bg COLORE          colore di sfondo (default #101010)
-chars STRINGA      caratteri usati (UTF-8; il font deve contenerli)
-font NOME          font (default "monospace")
-fontsize N         dimensione in pixel (default 32)
-cellw N -cellh N   dimensioni cella (default: automatiche dal font)
-brightness F       moltiplicatore di luminosità (default 1.0)
-glow F             alone neon 0..1 (default 0; costa più CPU)
-no-glow            disabilita l'alone
-vignette           scurisce i bordi (default)
-no-vignette        bordi senza vignettatura
-smooth             dissolvenza dei colori (default)
-no-smooth          cambio colore immediato
-speed MS           intervallo tra i glitch in ms (default 33)
-density F          frazione di celle che cambia a ogni glitch (default 0.05)
-fade MS            durata della dissolvenza (default 300)
-fps N              frame al secondo massimi (default 30)
-seed N             seme casuale
-duration SEC       esce dopo SEC secondi
-size WxH           dimensione finestra/anteprima/snapshot
-preview [WxH]      finestra di anteprima ridimensionabile
-root               disegna sulla root window
-window ID          disegna nella finestra X indicata
-snapshot FILE.png  salva un fotogramma ed esce
-help               aiuto
-version            versione
```

Sono accettate sia le opzioni con un trattino (`-glow`) sia quelle con due
trattini (`--glow`), per compatibilità con xscreensaver.

### Esempi di palette

Ancora più brillante:

```bash
letterglitch -colors "#07fdd7,#00fff0,#7bffcf,#017e6b,#241a38" -glow 0.35
```

Solo ciano/teal:

```bash
letterglitch -colors "#07fdd7,#00e0c0,#013d35"
```

Con accenti viola:

```bash
letterglitch -colors "#A476FF,#07fdd7,#241a38"
```

Più denso (più celle, più CPU):

```bash
letterglitch -fontsize 20
```

Più grande e leggibile:

```bash
letterglitch -fontsize 40
```

---

## Disinstallazione

### Pacchetto Debian/Ubuntu

```bash
sudo apt remove letterglitch
```

### Pacchetto Fedora/RHEL

```bash
sudo dnf remove letterglitch
```

### Installer .run

```bash
./letterglitch-1.3.1.run --uninstall
```

Rimuove binari, voce in `~/.xscreensaver`, XML e voce nel menu.

---

## Compilare i pacchetti

I pacchetti vengono creati in `dist/`.

### Tutti

```bash
packaging/build-all.sh
```

### Solo Debian/Ubuntu

Richiede `dpkg-deb`:

```bash
packaging/build-deb.sh
```

### Solo Fedora/RHEL

Richiede `rpmbuild`:

```bash
packaging/build-rpm.sh
```

### Solo integratori

Il `.run`:

```bash
./make-run.sh
```

---

## Come funziona

- griglia di caratteri con cella pari all'avanzamento del font monospace
  (32 px → circa 19×40 px per cella)
- ogni `speed` ms una frazione `density` delle celle riceve un nuovo
  carattere e un nuovo colore target
- il colore corrente interpola verso il target in `fade` ms
- la vignettatura è applicata al momento del disegno, sfumando i colori verso
  lo sfondo
- il frame viene disegnato in un'immagine cairo e trasferito alla finestra
  con MIT-SHM; solo le celle cambiate vengono ridisegnate
- l'alone opzionale disegna la scena su una superficie a 1/4 di risoluzione,
  la sfoca e la somma al frame
- con xscreensaver il programma disegna nella finestra indicata da
  `$XSCREENSAVER_WINDOW`
- con xscreensaver-settings il pannello dei parametri viene generato da
  `letterglitch.xml`

### Prestazioni

Ogni glifo viene renderizzato una volta sola e poi copiato nel buffer; al
server X vengono inviate solo le fasce modificate. Con `-glow` l'alone si
aggiorna un frame su due.

---

## Problemi comuni

### Il pulsante Documentazione mostra "URI non supportato"

`xscreensaver-settings` apre il manuale con la risorsa X `manualCommand`, che
di default usa `xdg-open man:...`. Su alcuni sistemi `xdg-open` passa l'URI a
Chrome, che non supporta lo schema `man:`.

L'installer `.run` imposta automaticamente un terminale in `~/.Xresources`.
Se hai installato il pacchetto `.deb`/`.rpm` e il problema resta, aggiungi a
mano:

```bash
cat >> ~/.Xresources <<'EOF'
*manualCommand: xfce4-terminal --title='%s manual' --hold --command='man %s'
EOF
xrdb -merge ~/.Xresources
```

Se non usi `xfce4-terminal`, sostituiscilo con `xterm -T '%s manual' -e man %s`
o con il tuo terminale preferito. Riapri `xscreensaver-settings`.

### Wayland

Il programma disegna su X11. Su una sessione Wayland funziona tramite
XWayland, ma il salvaschermo deve essere avviato da un demone X11
(xscreensaver o xfce4-screensaver).

---

## Supporta il progetto

LetterGlItCh è gratuito e senza paywall. Se ti è utile, puoi sostenere lo
sviluppo:

- **PayPal**: [Dona con PayPal](https://www.paypal.com/donate/?business=azanzani%40gmail.com&item_name=LetterGlItCh)
- **Ko-fi**: [ko-fi.com/buzzqw](https://ko-fi.com/buzzqw)

Grazie!

---

## Licenza

Distribuito con licenza **MIT**. Vedi [LICENSE](LICENSE).

Il nome "LetterGlitch" si riferisce all'effetto originale del sito
[tpoe.dev](https://tpoe.dev/); questo progetto è un'implementazione
indipendente per X11 e non è affiliato con tpoe.dev.
