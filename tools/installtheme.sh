#!/bin/bash

set -e

#GITHUB="https://github.com/emexthecat/sDesktop-exampletheme/archive/refs/tags/v0.1.2.zip"
RESOURCE="resource-config"
ZIP="v0.1.2.zip"

echo "=> Enter your release link: "
read -r GITHUB

if [ -z "$GITHUB"]; then
    echo " + you didnt give me a link; exiting :C"
    exit 1;
fi

echo ":: mkdir $RESOURCE"
mkdir -p "$RESOURCE"

echo ":: download config"
curl -L "$GITHUB" -o "$ZIP"
echo ":: extracting"
unzip -o "$ZIP" -d "$RESOURCE"

echo "=> done"
