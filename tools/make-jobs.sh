#!/bin/bash
# make-jobs.sh FOLDER: makes the files that the job lists in docs/measurements work on (about 5 GB).
set -e; mkdir -p "$1/many" "$1/r" "$1/r2" "$1/c2"; cd "$1"
openssl rand 1500000000 > big.bin; head -c 500000000 big.bin > mid.bin; cp --reflink=auto big.bin big.bin.copy
ffmpeg -v error -y -f lavfi -i testsrc2=size=1920x1080:rate=30 -t 60 -c:v libx264 -preset ultrafast film.mkv
ffmpeg -v error -y -i film.mkv -c copy film.mp4
for i in $(seq 300); do dd if=big.bin of=many/$i bs=1M count=$((1 + i % 9)) skip=$i status=none; done
zstd -q -f -1 big.bin -o big.zst; zstd -q -f -1 mid.bin -o mid.zst
