#!/bin/sh
# Star Fox 64 (Starship) on the Miyoo Mini Plus
cd "$(dirname "$0")" || exit 1
PATH="$PATH:/mnt/SDCARD/.tmp_update/bin"
unset LD_PRELOAD
export LD_LIBRARY_PATH="/config/lib:/customer/lib:$LD_LIBRARY_PATH"

# setting NAME: value from settings.txt in lower case (the file may have Windows line ends)
setting() {
    sed -n "s/^[[:space:]]*$1[[:space:]]*=[[:space:]]*\([A-Za-z]*\).*/\1/p" settings.txt 2>/dev/null | tail -n 1 | tr 'A-Z' 'a-z'
}

# Language: settings.txt, otherwise the one of Onion
language=$(setting LANGUAGE)
case "$language" in
    de | fr | en) ;;
    *) language=$(sed -n 's/.*"language"[^"]*"\([a-z]*\)\.lang.*/\1/p' /appconfigs/system.json 2>/dev/null) ;;
esac
voices=$(setting VOICES)

# say EN DE FR: the text in the right language
say() {
    case "$language" in
        de) echo "$2" ;;
        fr) echo "$3" ;;
        *) echo "$1" ;;
    esac
}

# close_panel SECONDS: waits for the panel to close by itself, then ends it, so that it can never block the game
close_panel() {
    n=0
    while [ $n -lt "$1" ] && kill -0 $panel 2>/dev/null; do
        sleep 1
        n=$((n + 1))
    done
    if kill $panel 2>/dev/null; then
        sleep 1
        kill -9 $panel 2>/dev/null
    fi
    rm -f /tmp/dismiss_info_panel
}

message() {
    echo "$1" >> convert.log
    infoPanel --title "Star Fox 64" --message "$1" --auto &
    panel=$!
    close_panel 8
}

# First start: create sf64.o2r from the ROM. The ROM is only read.
convert_rom() {
    : > convert.log
    set --
    for rom in *; do
        case "$rom" in
            *.[zZnNvV]64) [ -f "$rom" ] && set -- "$@" "$rom" ;;
        esac
    done
    if [ $# = 0 ]; then
        message "$(say 'No ROM found.\nCopy your own ROM (.z64, .n64, .v64) to\nRoms/PORTS/Games/StarFox64' \
            'Keine ROM gefunden.\nKopiere deine eigene ROM (.z64, .n64, .v64) nach\nRoms/PORTS/Games/StarFox64' \
            'Aucune ROM.\nCopiez votre ROM (.z64, .n64, .v64) dans\nRoms/PORTS/Games/StarFox64')"
        return 1
    fi

    rm -f /tmp/dismiss_info_panel
    infoPanel --title "Star Fox 64" --persistent --no-footer --message "$(say \
        'Preparing the game data ...\nThis happens only once and takes about\n2 minutes. Please do not switch off.' \
        'Spieldaten werden vorbereitet ...\nDas passiert nur einmal und dauert etwa\n2 Minuten. Bitte nicht ausschalten.' \
        'Préparation des données ...\nUne seule fois, environ 2 minutes.\nVeuillez ne pas éteindre.')" &
    panel=$!
    result=1
    for rom in "$@"; do
        echo "== $rom" >> convert.log
        # The archive gets its name only when it is complete
        if ./mkassets convert -o sf64.tmp "$rom" >> convert.log 2>&1 && [ -s sf64.tmp ]; then
            sync
            mv -f sf64.tmp sf64.o2r && sync && result=0
            break
        fi
        rm -f sf64.tmp
    done
    touch /tmp/dismiss_info_panel
    close_panel 3

    [ $result = 0 ] || message "$(say 'This ROM could not be used.\nSupported: USA 1.0, USA 1.1, Europe\nDetails: convert.log' \
        'Diese ROM ist nicht verwendbar.\nMöglich: USA 1.0, USA 1.1, Europa\nDetails: convert.log' \
        'ROM non utilisable.\nPossible : USA 1.0, USA 1.1, Europe\nDétails : convert.log')"
    return $result
}

[ -s sf64.o2r ] || convert_rom || exit 1

export SHIP_HOME="$PWD" SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
export SF64_LANGUAGE="$language"
[ -n "$voices" ] && export SF64_VOICES="$voices"
export SOFT_STATS=900
[ -f log.txt ] && mv -f log.txt log-previous.txt
./Starship > log.txt 2>&1
echo "exit code $?" >> log.txt
sync
