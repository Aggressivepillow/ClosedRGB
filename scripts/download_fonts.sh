#!/bin/bash
# Simple helper to download free fonts into assets/fonts/
# Requires curl. Run from the ClosedRGB root.

mkdir -p assets/fonts
cd assets/fonts || exit 1

echo "Downloading free fonts..."

# Roboto
curl -L -o Roboto-Regular.ttf "https://github.com/google/fonts/raw/main/apache/roboto/Roboto-Regular.ttf" || echo "Roboto failed"

# Open Sans
curl -L -o OpenSans-Regular.ttf "https://github.com/google/fonts/raw/main/ofl/opensans/OpenSans-Regular.ttf" || echo "Open Sans failed"

# Noto Sans
curl -L -o NotoSans-Regular.ttf "https://github.com/google/fonts/raw/main/ofl/notosans/NotoSans-Regular.ttf" || echo "Noto Sans failed"

# Source Code Pro
curl -L -o SourceCodePro-Regular.ttf "https://github.com/google/fonts/raw/main/ofl/sourcecodepro/SourceCodePro-Regular.ttf" || echo "Source Code Pro failed"

# Inter (from rsms)
curl -L -o Inter-Regular.ttf "https://github.com/rsms/inter/raw/master/docs/font-files/Inter-Regular.ttf" || echo "Inter failed"

echo "Done. Check the files above."
echo "JetBrains Mono must be downloaded manually from https://www.jetbrains.com/lp/mono/"
