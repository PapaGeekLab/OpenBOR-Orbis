# NOTICE / Crédits

OpenBOR PS4 is a port of **OpenBOR**, not a new engine. All the game engine work belongs to its authors.
OpenBOR PS4 est un portage d'**OpenBOR**, pas un nouveau moteur. Tout le travail sur le moteur revient à ses auteurs.

| Composant / Component | Auteurs / Authors | Licence | Lien / Link |
|---|---|---|---|
| OpenBOR | Senile Team, OpenBOR Team, DCurrent and contributors | BSD 3-Clause | https://github.com/DCurrent/openbor |
| SDL2 (PS4 port, timer/joystick/audio only) | Sam Lantinga and contributors; PS4 port by the PacBrew team | zlib | https://github.com/libsdl-org/SDL , https://github.com/PacBrew |
| libpng | PNG Reference Library authors | libpng licence (PNG Reference Library License v2) | http://www.libpng.org |
| zlib | Jean-loup Gailly, Mark Adler | zlib | https://zlib.net |
| libogg, libvorbis | Xiph.Org Foundation | BSD 3-Clause | https://xiph.org |
| libsamplerate | Erik de Castro Lopo | BSD 2-Clause | https://github.com/libsndfile/libsamplerate |
| OpenOrbis PS4 toolchain | OpenOrbis team | GPL-3.0 (tools only, not linked into the game code) | https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain |
| PacBrew PS4 packages | PacBrew team | per package | https://github.com/PacBrew/pacbrew-packages |

`patch/obps4_loadimg_2024.c` is OpenBOR's own `loadimg.c` from commit `c2cf576acf` (2024-04-23). It reads .gif, .pcx and .bmp images, which many older modules still use.
`patch/obps4_loadimg_2024.c` est le `loadimg.c` d'OpenBOR au commit `c2cf576acf` (23/04/2024). Il lit les images .gif, .pcx et .bmp, encore utilisées par beaucoup d'anciens modules.

The PS4 crash-report method (signal numbers and context offset of the PS4 kernel) follows the public work of the PS4 homebrew community.
La méthode du rapport de plantage (numéros de signaux et position du contexte sur le noyau PS4) suit le travail public de la communauté homebrew PS4.

PlayStation and PS4 are trademarks of Sony Interactive Entertainment. This project is not affiliated with or endorsed by Sony.
PlayStation et PS4 sont des marques de Sony Interactive Entertainment. Ce projet n'est ni affilié à Sony ni approuvé par Sony.
