#define _GNU_SOURCE
#include <dirent.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/mount.h>
#include <unistd.h>

#include <drm/drm.h>
#include <drm/drm_fourcc.h>
#include <drm/drm_mode.h>

#define EMUL_DIR "/sys/kernel/debug/drm_panic_image_emul"

static void export_emul_images(void)
{
	DIR *d = opendir(EMUL_DIR);
	struct dirent *e;
	int out = open("/dev/vda", O_WRONLY);
	char zero[72] = { 0 };

	if (!d || out < 0) {
		printf("init: no emul images or no /dev/vda\n");
		return;
	}
	while ((e = readdir(d))) {
		char path[512], name[64] = { 0 };
		size_t cap = 8 << 20, len = 0;
		char *buf = malloc(cap);
		uint64_t size;
		ssize_t n;
		int fd;

		if (e->d_name[0] == '.')
			continue;
		snprintf(path, sizeof(path), EMUL_DIR "/%s", e->d_name);
		fd = open(path, O_RDONLY);
		while ((n = read(fd, buf + len, cap - len)) > 0) {
			len += n;
			if (len == cap)
				buf = realloc(buf, cap *= 2);
		}
		close(fd);
		snprintf(name, sizeof(name), "%.63s", e->d_name);
		size = len;
		write(out, name, sizeof(name));
		write(out, &size, sizeof(size));
		write(out, buf, len);
		free(buf);
		printf("init: exported %s (%zu bytes)\n", name, len);
	}
	write(out, zero, sizeof(zero));
	fsync(out);
	close(out);
	closedir(d);
}

static void fill_rect(uint32_t *px, uint32_t pitch, int x0, int y0, int w, int h, uint32_t c)
{
	for (int y = y0; y < y0 + h; y++)
		for (int x = x0; x < x0 + w; x++)
			px[y * (pitch / 4) + x] = c;
}

static void draw_desktop(uint32_t *px, uint32_t pitch, int w, int h)
{
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++)
			px[y * (pitch / 4) + x] = (0x20 + 0x60 * x / w) << 16 |
						  (0x40 + 0x40 * y / h) << 8 | 0x90;
	fill_rect(px, pitch, 0, 0, w, h / 34, 0x202020);
	fill_rect(px, pitch, w * 10 / 96, h * 10 / 72, w * 45 / 96, h * 40 / 72, 0xf0f0f0);
	fill_rect(px, pitch, w * 10 / 96, h * 10 / 72, w * 45 / 96, h / 27, 0x3c3c3c);
	fill_rect(px, pitch, w * 40 / 96, h * 27 / 72, w * 40 / 96, h * 33 / 72, 0x1e1e1e);
	fill_rect(px, pitch, w * 40 / 96, h * 27 / 72, w * 40 / 96, h / 27, 0x3c3c3c);
	fill_rect(px, pitch, w * 33 / 96, h * 67 / 72, w * 30 / 96, h * 4 / 72, 0x303030);
}

static int take_screen(void)
{
	struct drm_mode_card_res res = { 0 };
	uint32_t conn_ids[8], crtc_ids[8], enc_ids[8], fb_ids[8];
	struct drm_mode_modeinfo mode = { 0 };
	uint32_t conn_id = 0, crtc_id = 0, enc_id = 0;
	int fd = open("/dev/dri/card0", O_RDWR | O_CLOEXEC);

	if (fd < 0)
		return -1;
	if (ioctl(fd, DRM_IOCTL_MODE_GETRESOURCES, &res))
		return -1;
	res.count_connectors = res.count_connectors > 8 ? 8 : res.count_connectors;
	res.count_crtcs = res.count_crtcs > 8 ? 8 : res.count_crtcs;
	res.count_encoders = res.count_encoders > 8 ? 8 : res.count_encoders;
	res.count_fbs = res.count_fbs > 8 ? 8 : res.count_fbs;
	res.connector_id_ptr = (uintptr_t)conn_ids;
	res.crtc_id_ptr = (uintptr_t)crtc_ids;
	res.encoder_id_ptr = (uintptr_t)enc_ids;
	res.fb_id_ptr = (uintptr_t)fb_ids;
	if (ioctl(fd, DRM_IOCTL_MODE_GETRESOURCES, &res))
		return -1;

	for (uint32_t i = 0; i < res.count_connectors && !conn_id; i++) {
		struct drm_mode_get_connector c = { .connector_id = conn_ids[i] };
		struct drm_mode_modeinfo *modes;
		uint32_t encs[8];

		if (ioctl(fd, DRM_IOCTL_MODE_GETCONNECTOR, &c) || c.connection != 1 || !c.count_modes)
			continue;
		modes = calloc(c.count_modes, sizeof(*modes));
		c.modes_ptr = (uintptr_t)modes;
		c.count_encoders = c.count_encoders > 8 ? 8 : c.count_encoders;
		c.encoders_ptr = (uintptr_t)encs;
		c.count_props = 0;
		if (ioctl(fd, DRM_IOCTL_MODE_GETCONNECTOR, &c))
			continue;
		unsigned int want_w = 0, want_h = 0;
		const char *want = getenv("desktop_mode");

		if (want)
			sscanf(want, "%ux%u", &want_w, &want_h);
		mode = modes[0];
		for (uint32_t m = 0; m < c.count_modes; m++)
			if (modes[m].type & DRM_MODE_TYPE_PREFERRED) {
				mode = modes[m];
				break;
			}
		for (uint32_t m = 0; m < c.count_modes; m++)
			if (modes[m].hdisplay == want_w && modes[m].vdisplay == want_h) {
				mode = modes[m];
				break;
			}
		conn_id = c.connector_id;
		enc_id = c.encoder_id ? c.encoder_id : (c.count_encoders ? encs[0] : 0);
	}
	if (!conn_id)
		return -1;
	if (enc_id) {
		struct drm_mode_get_encoder e = { .encoder_id = enc_id };

		if (!ioctl(fd, DRM_IOCTL_MODE_GETENCODER, &e))
			crtc_id = e.crtc_id;
	}
	if (!crtc_id)
		crtc_id = crtc_ids[0];

	struct drm_mode_create_dumb cd = { .width = mode.hdisplay, .height = mode.vdisplay, .bpp = 32 };
	if (ioctl(fd, DRM_IOCTL_MODE_CREATE_DUMB, &cd))
		return -1;

	struct drm_mode_fb_cmd2 fb = {
		.width = mode.hdisplay, .height = mode.vdisplay,
		.pixel_format = DRM_FORMAT_XRGB8888,
		.handles = { cd.handle }, .pitches = { cd.pitch },
	};
	if (ioctl(fd, DRM_IOCTL_MODE_ADDFB2, &fb))
		return -1;

	struct drm_mode_map_dumb md = { .handle = cd.handle };
	if (ioctl(fd, DRM_IOCTL_MODE_MAP_DUMB, &md))
		return -1;
	uint32_t *px = mmap(NULL, cd.size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, md.offset);
	if (px == MAP_FAILED)
		return -1;
	draw_desktop(px, cd.pitch, mode.hdisplay, mode.vdisplay);

	struct drm_mode_crtc crtc = {
		.crtc_id = crtc_id, .fb_id = fb.fb_id,
		.set_connectors_ptr = (uintptr_t)&conn_id, .count_connectors = 1,
		.mode = mode, .mode_valid = 1,
	};
	if (ioctl(fd, DRM_IOCTL_MODE_SETCRTC, &crtc))
		return -1;

	struct drm_mode_fb_dirty_cmd dirty = { .fb_id = fb.fb_id };
	ioctl(fd, DRM_IOCTL_MODE_DIRTYFB, &dirty);

	printf("init: desktop up on crtc %u, %ux%u, pitch %u\n", crtc_id, mode.hdisplay,
	       mode.vdisplay, cd.pitch);
	return fd;
}

int main(void)
{
	static const char host[] = "qemu-desktop";
	int fd;

	mount("devtmpfs", "/dev", "devtmpfs", 0, NULL);
	mount("proc", "/proc", "proc", 0, NULL);
	mount("sysfs", "/sys", "sysfs", 0, NULL);
	mount("debugfs", "/sys/kernel/debug", "debugfs", 0, NULL);

	export_emul_images();
	sethostname(host, sizeof(host) - 1);

	if (take_screen() < 0)
		printf("init: could not take the screen\n");
	sleep(5);

	fd = open("/proc/sysrq-trigger", O_WRONLY);
	write(fd, "c", 1);
	for (;;)
		pause();
}
