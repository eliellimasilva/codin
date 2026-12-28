#!/bin/bash
# Bash sample
NAME="world"
for i in 1 2 3; do
    echo "hello $NAME ($i)"
done
if [ "$NAME" = "world" ]; then
    echo "ok"
fi
