#!/bin/bash
# Crea el instalador .pkg de Eazy Keys para macOS.
# Uso: build_pkg.sh <version> <ruta a EazyKeys_artefacts/Release> <salida.pkg>
set -euo pipefail

VERSION="$1"
ARTEFACTS="$2"
OUTPUT="$3"
WORK="$(mktemp -d)"

make_component () {
    local name="$1" bundle="$2" dest="$3" id="$4"
    local root="$WORK/root-$name"
    mkdir -p "$root$dest"
    cp -R "$bundle" "$root$dest/"

    # Evita que el instalador "reubique" el plugin en otra carpeta si ya existe una copia
    pkgbuild --analyze --root "$root" "$WORK/$name.plist"
    local count
    count=$(/usr/libexec/PlistBuddy -c "Print" "$WORK/$name.plist" | grep -c "BundleIsRelocatable" || true)
    for ((i = 0; i < count; i++)); do
        /usr/libexec/PlistBuddy -c "Set :$i:BundleIsRelocatable false" "$WORK/$name.plist"
    done

    pkgbuild --root "$root" --component-plist "$WORK/$name.plist" \
             --identifier "$id" --version "$VERSION" --install-location / \
             "$WORK/$name.pkg"
}

make_component vst3 "$ARTEFACTS/VST3/Eazy Keys.vst3" "/Library/Audio/Plug-Ins/VST3" "com.eazyaudio.eazykeys.vst3"

CHOICES='<choice id="vst3" title="VST3" description="FL Studio, Cubase, Ableton Live, Studio One, Reaper..."><pkg-ref id="com.eazyaudio.eazykeys.vst3"/></choice>'
OUTLINE='<line choice="vst3"/>'
REFS='<pkg-ref id="com.eazyaudio.eazykeys.vst3" version="'"$VERSION"'">vst3.pkg</pkg-ref>'

if [ -d "$ARTEFACTS/AU/Eazy Keys.component" ]; then
    make_component au "$ARTEFACTS/AU/Eazy Keys.component" "/Library/Audio/Plug-Ins/Components" "com.eazyaudio.eazykeys.au"
    CHOICES="$CHOICES"'<choice id="au" title="Audio Unit (AU)" description="Logic Pro, GarageBand, MainStage"><pkg-ref id="com.eazyaudio.eazykeys.au"/></choice>'
    OUTLINE="$OUTLINE"'<line choice="au"/>'
    REFS="$REFS"'<pkg-ref id="com.eazyaudio.eazykeys.au" version="'"$VERSION"'">au.pkg</pkg-ref>'
fi

if [ -d "$ARTEFACTS/AAX/Eazy Keys.aaxplugin" ]; then
    make_component aax "$ARTEFACTS/AAX/Eazy Keys.aaxplugin" "/Library/Application Support/Avid/Audio/Plug-Ins" "com.eazyaudio.eazykeys.aax"
    CHOICES="$CHOICES"'<choice id="aax" title="AAX (Pro Tools)" description="Pro Tools"><pkg-ref id="com.eazyaudio.eazykeys.aax"/></choice>'
    OUTLINE="$OUTLINE"'<line choice="aax"/>'
    REFS="$REFS"'<pkg-ref id="com.eazyaudio.eazykeys.aax" version="'"$VERSION"'">aax.pkg</pkg-ref>'
fi

if [ -d "$ARTEFACTS/Standalone/Eazy Keys.app" ]; then
    make_component app "$ARTEFACTS/Standalone/Eazy Keys.app" "/Applications" "com.eazyaudio.eazykeys.app"
    CHOICES="$CHOICES"'<choice id="app" title="Eazy Keys (app)" description="Programa sin DAW / standalone app"><pkg-ref id="com.eazyaudio.eazykeys.app"/></choice>'
    OUTLINE="$OUTLINE"'<line choice="app"/>'
    REFS="$REFS"'<pkg-ref id="com.eazyaudio.eazykeys.app" version="'"$VERSION"'">app.pkg</pkg-ref>'
fi

# Guías de instalación en PDF (ES / EN)
GUIDES="$(cd "$(dirname "$0")/../guide/pdf" && pwd)"
DOCROOT="$WORK/root-docs/Library/Application Support/Eazy Audio/Eazy Keys"
mkdir -p "$DOCROOT"
cp "$GUIDES"/*.pdf "$DOCROOT/"
pkgbuild --root "$WORK/root-docs" --identifier "com.eazyaudio.eazykeys.docs" --version "$VERSION" \
         --install-location / "$WORK/docs.pkg"
CHOICES="$CHOICES"'<choice id="docs" title="Guías / Guides (PDF)" description="Guía de instalación en español e inglés"><pkg-ref id="com.eazyaudio.eazykeys.docs"/></choice>'
OUTLINE="$OUTLINE"'<line choice="docs"/>'
REFS="$REFS"'<pkg-ref id="com.eazyaudio.eazykeys.docs" version="'"$VERSION"'">docs.pkg</pkg-ref>'

cat > "$WORK/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
    <title>Eazy Keys $VERSION</title>
    <options customize="allow" require-scripts="false" hostArchitectures="arm64,x86_64"/>
    <domains enable_anywhere="false" enable_currentUserHome="false" enable_localSystem="true"/>
    <choices-outline>$OUTLINE</choices-outline>
    $CHOICES
    $REFS
</installer-gui-script>
XML

productbuild --distribution "$WORK/distribution.xml" --package-path "$WORK" "$OUTPUT"
echo "Created $OUTPUT"
