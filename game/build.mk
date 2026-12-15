GAME := build/game
DG := $(GAME)/src
PICO := $(GAME)/pico/usr/lib/picolibc/aarch64-linux-gnu
GAME_CC := $(LLVM)clang --target=aarch64-none-elf -Os -ffreestanding -fwrapv \
       -isystem $(PICO)/include -I$(DG) -D_DEFAULT_SOURCE -DNORMALUNIX -DLINUX \
       -DDOOMGENERIC_RESX=320 -DDOOMGENERIC_RESY=200 -fno-stack-protector \
       -ffunction-sections -fdata-sections -fno-strict-aliasing -MMD -MP

MODULES := dummy.o am_map.o doomdef.o doomstat.o dstrings.o d_event.o d_items.o d_iwad.o d_loop.o d_main.o d_mode.o d_net.o f_finale.o f_wipe.o g_game.o hu_lib.o hu_stuff.o info.o i_cdmus.o i_endoom.o i_joystick.o i_scale.o i_sound.o i_system.o i_timer.o memio.o m_argv.o m_bbox.o m_cheat.o m_config.o m_controls.o m_fixed.o m_menu.o m_misc.o m_random.o p_ceilng.o p_doors.o p_enemy.o p_floor.o p_inter.o p_lights.o p_map.o p_maputl.o p_mobj.o p_plats.o p_pspr.o p_saveg.o p_setup.o p_sight.o p_spec.o p_switch.o p_telept.o p_tick.o p_user.o r_bsp.o r_data.o r_draw.o r_main.o r_plane.o r_segs.o r_sky.o r_things.o sha1.o sounds.o statdump.o st_lib.o st_stuff.o s_sound.o tables.o v_video.o wi_stuff.o w_checksum.o w_file.o w_main.o w_wad.o z_zone.o i_input.o i_video.o doomgeneric.o
GAME_OBJS := $(addprefix $(GAME)/obj/,$(MODULES))

$(GAME)/ready: game/prepare.py
	python3 game/prepare.py sources
	@touch $@

$(GAME_OBJS): $(GAME)/obj/%.o: $(GAME)/ready game/build.mk game/flags.py
	@mkdir -p $(@D)
	$(GAME_CC) -ffixed-x18 -S $(DG)/$*.c -o $(@:.o=.s) -MT $@
	python3 game/flags.py $(@:.o=.s)
	$(LLVM)clang --target=aarch64-none-elf -c $(@:.o=.s) -o $@

.PHONY: game-objects
game-objects: $(GAME_OBJS)
-include $(wildcard $(GAME)/obj/*.d)
$(GAME)/guest.o: game/guest.c arm/abi.h arm/game.h $(GAME)/ready
	$(GAME_CC) -Iarm -Ikernel -c $< -o $@
build/bin/doom.elf: $(GAME_OBJS) $(GAME)/guest.o game/game.ld
	@mkdir -p $(@D)
	$(ALD) -s --gc-sections -z max-page-size=4096 -T game/game.ld -o $@ $(GAME)/guest.o $(GAME_OBJS) -L$(PICO)/lib -lc -lm

.PHONY: game-volume free-volume
game-volume:
	python3 game/prepare.py local
free-volume:
	python3 game/prepare.py free
GAME_DISK := -drive file=build/game/game.img,format=raw,readonly=on,if=none,id=game -device virtio-blk-device,drive=game
