set -e
cc -O2 -DE3D_HOST -DPREVIEW -I../../e3d/include main.c flight.c ../../build/plates.o ../../e3d/src/*.c -lm -o ../../build/prev
../../build/prev > ../../build/photos
ffmpeg -loglevel error -y -f rawvideo -pix_fmt rgb565le -s 640x360 -i ../../build/photos ../../build/v%d.png
