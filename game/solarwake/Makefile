PAPP_LAUNCHER ?= ../ESP32_P4_Launcher
CPPFLAGS += -I$(PAPP_LAUNCHER)/papp-sdk/include -I$(PAPP_LAUNCHER)/components/papp_abi/include -Ie3d/include -Ie3d/src
CFLAGS += -O2 -std=gnu11 -Wall -Wextra -Werror
SCENE = game/solarwake/scene.c e3d/src/e3d.c e3d/src/e3d_render.c e3d/src/e3d_simd_pie.c e3d/src/e3d_simd_espv.c
.PHONY: check
check:
	mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -fsyntax-only game/solarwake/main.c $(SCENE)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SAN) -DE3D_HOST game/solarwake/check.c $(SCENE) -lm -o build/check
	./build/check
