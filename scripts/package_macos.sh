#!/usr/bin/env bash
# Crea l'installer .pkg (VST3 + AU + app) e lo .zip per macOS.
# Uso: package_macos.sh <cartella_artefatti> <versione> <cartella_output>
set -euo pipefail

ART="$1"
VERSION="$2"
OUT="$3"
NAME="Alpha COX"
ID="com.alphaplugins.alphacox"

mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd)"
WORK="$(mktemp -d)"

make_component () {
    local src="$1" dest="$2" suffix="$3"
    local root="$WORK/root-$suffix"
    mkdir -p "$root"
    cp -R "$src" "$root/"

    # Impedisce a Installer di "ricollocare" il bundle se ne esiste una copia altrove
    pkgbuild --analyze --root "$root" "$WORK/$suffix.plist"
    /usr/libexec/PlistBuddy -c "Set :0:BundleIsRelocatable false" "$WORK/$suffix.plist" || true

    pkgbuild --root "$root" \
             --component-plist "$WORK/$suffix.plist" \
             --identifier "$ID.$suffix" \
             --version "$VERSION" \
             --install-location "$dest" \
             "$WORK/AlphaCOX-$suffix.pkg"
}

make_component "$ART/VST3/$NAME.vst3"       "/Library/Audio/Plug-Ins/VST3"       vst3
make_component "$ART/AU/$NAME.component"    "/Library/Audio/Plug-Ins/Components" au
make_component "$ART/Standalone/$NAME.app"  "/Applications"                      app

cat > "$WORK/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
    <title>Alpha COX $VERSION</title>
    <organization>$ID</organization>
    <options customize="allow" require-scripts="false" hostArchitectures="arm64,x86_64"/>
    <domains enable_localSystem="true"/>
    <choices-outline>
        <line choice="vst3"/>
        <line choice="au"/>
        <line choice="app"/>
    </choices-outline>
    <choice id="vst3" title="VST3 (FL Studio, Ableton, Cubase, Premiere, DaVinci Resolve...)" start_selected="true">
        <pkg-ref id="$ID.vst3"/>
    </choice>
    <choice id="au" title="Audio Unit (Logic Pro, GarageBand, Final Cut Pro...)" start_selected="true">
        <pkg-ref id="$ID.au"/>
    </choice>
    <choice id="app" title="Applicazione Standalone" start_selected="true">
        <pkg-ref id="$ID.app"/>
    </choice>
    <pkg-ref id="$ID.vst3" version="$VERSION">AlphaCOX-vst3.pkg</pkg-ref>
    <pkg-ref id="$ID.au" version="$VERSION">AlphaCOX-au.pkg</pkg-ref>
    <pkg-ref id="$ID.app" version="$VERSION">AlphaCOX-app.pkg</pkg-ref>
</installer-gui-script>
XML

productbuild --distribution "$WORK/distribution.xml" --package-path "$WORK" "$OUT/Alpha-COX-$VERSION-macOS.pkg"

# Archivio zip per l'installazione manuale
ZIPDIR="$WORK/Alpha-COX-$VERSION-macOS"
mkdir -p "$ZIPDIR"
cp -R "$ART/VST3/$NAME.vst3" "$ART/AU/$NAME.component" "$ART/Standalone/$NAME.app" "$ZIPDIR/"
cat > "$ZIPDIR/LEGGIMI.txt" <<TXT
Alpha COX $VERSION - installazione manuale su macOS

1. Copia "Alpha COX.vst3"      in  /Library/Audio/Plug-Ins/VST3/
2. Copia "Alpha COX.component" in  /Library/Audio/Plug-Ins/Components/
3. Copia "Alpha COX.app"       in  /Applications/
4. Il plugin non e' firmato da Apple: apri il Terminale ed esegui

   sudo xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/VST3/Alpha COX.vst3" "/Library/Audio/Plug-Ins/Components/Alpha COX.component" "/Applications/Alpha COX.app"

5. Riavvia la DAW e fai una nuova scansione dei plugin.

Piu' semplice: usa il file .pkg, installa tutto in automatico.
TXT
(cd "$WORK" && ditto -c -k --sequesterRsrc --keepParent "Alpha-COX-$VERSION-macOS" "$OUT/Alpha-COX-$VERSION-macOS.zip")

ls -la "$OUT"
