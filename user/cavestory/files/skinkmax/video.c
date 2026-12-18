/*
 * NXEngine-evo on Skink Max: SDL's surfaces, images, window and renderer
 * (SDL.h, SDL_image.h), in software.
 *
 *   surfaces : 8 bits through a palette, or 32 in masks, as SDL's; BMPs
 *              read here, PNGs through libpng
 *   textures : a surface's picture in RGB565, with each pixel's alpha
 *              (none kept for a picture that's all opaque), copied onto
 *              the window as SDL's renderer copies, colour and alpha
 *              modulated, blended, mirrored, stretched
 *   window   : the screen itself: its RGB565 picture, shown at
 *              SDL_RenderPresent in the framebuffer's mode of its size
 *              (320x240, which the hardware doubles to 640x480), through
 *              libskinkmax
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#define _GNU_SOURCE

#include <errno.h>

#include <png.h>

#include "SDL.h"
#include "SDL_image.h"
#include "skinkmax.h"
#include <libskinkmax.h>

/* --------------------------------------------------------------- surfaces */

/* Made with the surface's pixels; not freed with it */
#define SM_PREALLOC 0x00000001

static SDL_Surface *new_surface(int width, int height, int depth, Uint32 Rmask,
								Uint32 Gmask, Uint32 Bmask, Uint32 Amask,
								void *pixels, int pitch)
{
	SDL_Surface *s;
	SDL_PixelFormat *f;

	if ((depth != 8 && depth != 32) || width <= 0 || height <= 0)
	{
		SM_SetError("only 8- and 32-bit surfaces, not %d", depth);
		return NULL;
	}
	s = calloc(1, sizeof(*s));
	f = calloc(1, sizeof(*f));
	if (!s || !f)
		goto fail;
	s->format = f;
	f->BitsPerPixel = (Uint8)depth;
	f->BytesPerPixel = (Uint8)(depth / 8);
	if (depth == 8)
	{
		int i;

		/* SDL's: a new 8-bit surface's palette is grey, white down */
		f->palette = calloc(1, sizeof(*f->palette));
		if (!f->palette)
			goto fail;
		f->palette->ncolors = 256;
		f->palette->colors = calloc(256, sizeof(SDL_Color));
		if (!f->palette->colors)
			goto fail;
		for (i = 0; i < 256; i++)
		{
			Uint8 v = (Uint8)(255 - i);
			f->palette->colors[i] = (SDL_Color){ v, v, v, 255 };
		}
	}
	else
	{
		f->Rmask = Rmask;
		f->Gmask = Gmask;
		f->Bmask = Bmask;
		f->Amask = Amask;
	}
	s->w = width;
	s->h = height;
	if (pixels)
	{
		s->flags = SM_PREALLOC;
		s->pixels = pixels;
		s->pitch = pitch;
	}
	else
	{
		s->pitch = (width * f->BytesPerPixel + 3) & ~3;
		s->pixels = calloc((size_t)s->pitch, (size_t)height);
		if (!s->pixels)
			goto fail;
	}
	return s;

fail:
	if (f && f->palette)
	{
		free(f->palette->colors);
		free(f->palette);
	}
	free(f);
	free(s);
	SM_SetError("out of memory for a %dx%d surface", width, height);
	return NULL;
}

SDL_Surface *SDL_CreateRGBSurface(Uint32 flags, int width, int height,
								  int depth, Uint32 Rmask, Uint32 Gmask,
								  Uint32 Bmask, Uint32 Amask)
{
	(void)flags;
	/* 24-bit surfaces, which the game makes to read the screen into */
	if (depth == 24 && width > 0 && height > 0)
	{
		SDL_Surface *s = calloc(1, sizeof(*s));
		SDL_PixelFormat *f = calloc(1, sizeof(*f));

		if (s && f)
		{
			f->BitsPerPixel = 24;
			f->BytesPerPixel = 3;
			f->Rmask = Rmask;
			f->Gmask = Gmask;
			f->Bmask = Bmask;
			s->format = f;
			s->w = width;
			s->h = height;
			s->pitch = (width * 3 + 3) & ~3;
			s->pixels = calloc((size_t)s->pitch, (size_t)height);
			if (s->pixels)
				return s;
		}
		free(f);
		free(s);
		SM_SetError("out of memory for a %dx%d surface", width, height);
		return NULL;
	}
	return new_surface(width, height, depth, Rmask, Gmask, Bmask, Amask, NULL, 0);
}

SDL_Surface *SDL_CreateRGBSurfaceFrom(void *pixels, int width, int height,
									  int depth, int pitch, Uint32 Rmask,
									  Uint32 Gmask, Uint32 Bmask, Uint32 Amask)
{
	return new_surface(width, height, depth, Rmask, Gmask, Bmask, Amask,
					   pixels, pitch);
}

void SDL_FreeSurface(SDL_Surface *surface)
{
	if (!surface)
		return;
	if (surface->format->palette)
	{
		free(surface->format->palette->colors);
		free(surface->format->palette);
	}
	free(surface->format);
	if (!(surface->flags & SM_PREALLOC))
		free(surface->pixels);
	free(surface);
}

int SDL_LockSurface(SDL_Surface *surface)
{
	(void)surface;
	return 0;
}

void SDL_UnlockSurface(SDL_Surface *surface)
{
	(void)surface;
}

/* A mask's lowest bit, and its width */
static int mask_shift(Uint32 mask)
{
	return mask ? __builtin_ctz(mask) : 0;
}

static Uint8 from_mask(Uint32 pixel, Uint32 mask)
{
	Uint32 v;
	int bits;

	if (!mask)
		return 0;
	v = (pixel & mask) >> mask_shift(mask);
	bits = __builtin_popcount(mask);
	if (bits >= 8)
		return (Uint8)(v >> (bits - 8));
	return (Uint8)(v * 255 / ((1u << bits) - 1));
}

static Uint32 to_mask(Uint8 v, Uint32 mask)
{
	int bits;

	if (!mask)
		return 0;
	bits = __builtin_popcount(mask);
	return (bits >= 8 ? (Uint32)v << (bits - 8) : (Uint32)v >> (8 - bits))
			   << mask_shift(mask) &
		   mask;
}

Uint32 SDL_MapRGB(const SDL_PixelFormat *format, Uint8 r, Uint8 g, Uint8 b)
{
	if (format->palette)
	{
		/* The nearest of the palette's colours, as SDL finds it */
		Uint32 best = 0, best_d = ~0u;
		int i;

		for (i = 0; i < format->palette->ncolors; i++)
		{
			const SDL_Color *c = &format->palette->colors[i];
			int dr = c->r - r, dg = c->g - g, db = c->b - b;
			Uint32 d = (Uint32)(dr * dr + dg * dg + db * db);

			if (d < best_d)
			{
				best_d = d;
				best = (Uint32)i;
				if (!d)
					break;
			}
		}
		return best;
	}
	return to_mask(r, format->Rmask) | to_mask(g, format->Gmask) |
		   to_mask(b, format->Bmask) | format->Amask;
}

int SDL_SetColorKey(SDL_Surface *surface, int flag, Uint32 key)
{
	surface->has_key = flag != 0;
	surface->key = key;
	return 0;
}

int SDL_GetColorKey(SDL_Surface *surface, Uint32 *key)
{
	if (!surface->has_key)
	{
		SM_SetError("no colour key");
		return -1;
	}
	if (key)
		*key = surface->key;
	return 0;
}

/* A pixel's colour, and its alpha: 0 where it's the colour key, as SDL
 * turns a key into alpha for the renderer (comparing the colour, not
 * the alpha) */
static void get_rgba(const SDL_Surface *s, int x, int y, Uint8 *r, Uint8 *g,
					 Uint8 *b, Uint8 *a)
{
	const SDL_PixelFormat *f = s->format;
	const Uint8 *row = (const Uint8 *)s->pixels + (size_t)y * s->pitch;

	if (f->BytesPerPixel == 1)
	{
		Uint8 i = row[x];
		const SDL_Color *c = &f->palette->colors[i];

		*r = c->r;
		*g = c->g;
		*b = c->b;
		*a = s->has_key && i == (Uint8)s->key ? 0 : 255;
	}
	else
	{
		Uint32 p;

		if (f->BytesPerPixel == 3)
			p = (Uint32)row[x * 3] | (Uint32)row[x * 3 + 1] << 8 |
				(Uint32)row[x * 3 + 2] << 16;
		else
			p = ((const Uint32 *)row)[x];
		*r = from_mask(p, f->Rmask);
		*g = from_mask(p, f->Gmask);
		*b = from_mask(p, f->Bmask);
		*a = f->Amask ? from_mask(p, f->Amask) : 255;
		if (s->has_key && (p & ~f->Amask) == (s->key & ~f->Amask))
			*a = 0;
	}
}

static void put_pixel(SDL_Surface *s, int x, int y, Uint32 pixel)
{
	Uint8 *row = (Uint8 *)s->pixels + (size_t)y * s->pitch;

	switch (s->format->BytesPerPixel)
	{
	case 1:
		row[x] = (Uint8)pixel;
		break;
	case 3:
		row[x * 3] = (Uint8)pixel;
		row[x * 3 + 1] = (Uint8)(pixel >> 8);
		row[x * 3 + 2] = (Uint8)(pixel >> 16);
		break;
	default:
		((Uint32 *)row)[x] = pixel;
	}
}

/* The part of r inside the w x h surface; false if none */
static int clip_rect(SDL_Rect *r, int w, int h)
{
	if (r->x < 0)
	{
		r->w += r->x;
		r->x = 0;
	}
	if (r->y < 0)
	{
		r->h += r->y;
		r->y = 0;
	}
	if (r->x + r->w > w)
		r->w = w - r->x;
	if (r->y + r->h > h)
		r->h = h - r->y;
	return r->w > 0 && r->h > 0;
}

int SDL_FillRect(SDL_Surface *dst, const SDL_Rect *rect, Uint32 color)
{
	SDL_Rect r = rect ? *rect : (SDL_Rect){ 0, 0, dst->w, dst->h };
	int x, y;

	if (!clip_rect(&r, dst->w, dst->h))
		return 0;
	for (y = r.y; y < r.y + r.h; y++)
	{
		for (x = r.x; x < r.x + r.w; x++)
			put_pixel(dst, x, y, color);
	}
	return 0;
}

/* Pixel by pixel, through each format's colours: the game blits only to
 * change a picture's format */
int SDL_BlitSurface(SDL_Surface *src, const SDL_Rect *srcrect,
					SDL_Surface *dst, SDL_Rect *dstrect)
{
	SDL_Rect s = srcrect ? *srcrect : (SDL_Rect){ 0, 0, src->w, src->h };
	SDL_Rect d = { dstrect ? dstrect->x : 0, dstrect ? dstrect->y : 0, 0, 0 };
	int x, y;

	if (!clip_rect(&s, src->w, src->h))
		return 0;
	d.w = s.w;
	d.h = s.h;
	if (d.x < 0)
		s.x -= d.x;
	if (d.y < 0)
		s.y -= d.y;
	if (!clip_rect(&d, dst->w, dst->h))
		return 0;
	for (y = 0; y < d.h; y++)
	{
		for (x = 0; x < d.w; x++)
		{
			Uint8 r, g, b, a;
			Uint32 p;

			get_rgba(src, s.x + x, s.y + y, &r, &g, &b, &a);
			if (!a && src->has_key)
				continue;
			p = SDL_MapRGB(dst->format, r, g, b);
			if (dst->format->Amask)
				p = (p & ~dst->format->Amask) | to_mask(a, dst->format->Amask);
			put_pixel(dst, d.x + x, d.y + y, p);
		}
	}
	if (dstrect)
		*dstrect = d;
	return 0;
}

/* ------------------------------------------------------------------- BMPs */

static Uint32 le32(const Uint8 *p)
{
	return (Uint32)p[0] | (Uint32)p[1] << 8 | (Uint32)p[2] << 16 |
		   (Uint32)p[3] << 24;
}

static Uint16 le16(const Uint8 *p)
{
	return (Uint16)(p[0] | p[1] << 8);
}

static Uint8 *read_file(const char *file, long *len)
{
	FILE *fp = fopen(file, "rb");
	Uint8 *data = NULL;

	if (!fp)
	{
		SM_SetError("%s: %s", file, strerror(errno));
		return NULL;
	}
	if (fseek(fp, 0, SEEK_END) == 0 && (*len = ftell(fp)) > 0 &&
		fseek(fp, 0, SEEK_SET) == 0 && (data = malloc((size_t)*len)) &&
		fread(data, 1, (size_t)*len, fp) == (size_t)*len)
	{
		fclose(fp);
		return data;
	}
	SM_SetError("%s: can't read it", file);
	free(data);
	fclose(fp);
	return NULL;
}

#define BI_RGB 0
#define BI_BITFIELDS 3

SDL_Surface *SDL_LoadBMP(const char *file)
{
	SDL_Surface *s = NULL;
	Uint8 *data;
	long len;
	Uint32 offset, hsize, compression, colours, Rmask, Gmask, Bmask, Amask;
	int width, height, bpp, bottom_up, pitch, x, y;

	data = read_file(file, &len);
	if (!data)
		return NULL;
	if (len < 54 || data[0] != 'B' || data[1] != 'M')
	{
		SM_SetError("%s: not a BMP", file);
		goto done;
	}
	offset = le32(data + 10);
	hsize = le32(data + 14);
	width = (int)le32(data + 18);
	height = (int)le32(data + 22);
	bpp = le16(data + 28);
	compression = le32(data + 30);
	colours = le32(data + 46);
	bottom_up = height > 0;
	if (height < 0)
		height = -height;
	if (hsize < 40 || width <= 0 || height <= 0 ||
		(bpp != 1 && bpp != 4 && bpp != 8 && bpp != 24 && bpp != 32) ||
		(compression != BI_RGB && !(compression == BI_BITFIELDS && bpp == 32)))
	{
		SM_SetError("%s: a BMP of a kind not read here (%d bits, compression %u)",
					file, bpp, (unsigned)compression);
		goto done;
	}
	pitch = ((width * bpp + 31) / 32) * 4;
	if (offset > (Uint32)len || (long)offset + (long)pitch * height > len)
	{
		SM_SetError("%s: cut short", file);
		goto done;
	}

	if (bpp <= 8)
	{
		const Uint8 *pal = data + 14 + hsize;
		Uint32 i;

		if (!colours || colours > (1u << bpp))
			colours = 1u << bpp;
		if (14 + hsize + colours * 4 > (Uint32)len)
		{
			SM_SetError("%s: cut short", file);
			goto done;
		}
		s = new_surface(width, height, 8, 0, 0, 0, 0, NULL, 0);
		if (!s)
			goto done;
		s->format->palette->ncolors = (int)colours;
		for (i = 0; i < colours; i++)
			s->format->palette->colors[i] =
				(SDL_Color){ pal[i * 4 + 2], pal[i * 4 + 1], pal[i * 4], 255 };
		for (y = 0; y < height; y++)
		{
			const Uint8 *from = data + offset + (size_t)(bottom_up ? height - 1 - y : y) * pitch;
			Uint8 *to = (Uint8 *)s->pixels + (size_t)y * s->pitch;

			for (x = 0; x < width; x++)
			{
				if (bpp == 8)
					to[x] = from[x];
				else if (bpp == 4)
					to[x] = (Uint8)(from[x / 2] >> (x & 1 ? 0 : 4) & 0x0f);
				else
					to[x] = (Uint8)(from[x / 8] >> (7 - (x & 7)) & 1);
			}
		}
		goto done;
	}

	/* 24 and 32 bits: to 32-bit surfaces, A R G B from the top */
	Rmask = 0x00ff0000;
	Gmask = 0x0000ff00;
	Bmask = 0x000000ff;
	Amask = 0;
	if (bpp == 32 && compression == BI_BITFIELDS)
	{
		/* The masks follow a 40-byte header, or are in a longer one's */
		if (14 + 40 + 12 > len)
		{
			SM_SetError("%s: cut short", file);
			goto done;
		}
		Rmask = le32(data + 54);
		Gmask = le32(data + 58);
		Bmask = le32(data + 62);
		if (hsize >= 56)
			Amask = le32(data + 66);
	}
	s = new_surface(width, height, 32, 0x00ff0000, 0x0000ff00, 0x000000ff,
					Amask ? 0xff000000 : 0, NULL, 0);
	if (!s)
		goto done;
	{
		int any_alpha = 0;

		for (y = 0; y < height; y++)
		{
			const Uint8 *from = data + offset + (size_t)(bottom_up ? height - 1 - y : y) * pitch;
			Uint32 *to = (Uint32 *)((Uint8 *)s->pixels + (size_t)y * s->pitch);

			for (x = 0; x < width; x++)
			{
				Uint32 p;
				Uint8 a = 255;

				if (bpp == 24)
				{
					to[x] = (Uint32)from[x * 3 + 2] << 16 |
							(Uint32)from[x * 3 + 1] << 8 | from[x * 3];
					continue;
				}
				p = le32(from + x * 4);
				if (Amask)
				{
					a = from_mask(p, Amask);
					any_alpha |= a;
				}
				to[x] = (Uint32)a << 24 | (Uint32)from_mask(p, Rmask) << 16 |
						(Uint32)from_mask(p, Gmask) << 8 | from_mask(p, Bmask);
			}
		}
		/* SDL's: an alpha that's all 0 isn't meant, so it's opaque */
		if (Amask && !any_alpha)
		{
			for (y = 0; y < height; y++)
			{
				Uint32 *row = (Uint32 *)((Uint8 *)s->pixels + (size_t)y * s->pitch);

				for (x = 0; x < width; x++)
					row[x] |= 0xff000000;
			}
		}
	}

done:
	free(data);
	return s;
}

/* ------------------------------------------------------------------- PNGs */

int IMG_Init(int flags)
{
	return flags & IMG_INIT_PNG;
}

SDL_Surface *IMG_Load(const char *file)
{
	png_image image;
	SDL_Surface *s;

	memset(&image, 0, sizeof(image));
	image.version = PNG_IMAGE_VERSION;
	if (!png_image_begin_read_from_file(&image, file))
	{
		SM_SetError("%s: %s", file, image.message);
		return NULL;
	}
	image.format = PNG_FORMAT_RGBA;
	s = new_surface((int)image.width, (int)image.height, 32,
#if SDL_BYTEORDER == SDL_LIL_ENDIAN
					0x000000ff, 0x0000ff00, 0x00ff0000, 0xff000000,
#else
					0xff000000, 0x00ff0000, 0x0000ff00, 0x000000ff,
#endif
					NULL, 0);
	if (!s)
	{
		png_image_free(&image);
		return NULL;
	}
	if (!png_image_finish_read(&image, NULL, s->pixels, s->pitch, NULL))
	{
		SM_SetError("%s: %s", file, image.message);
		SDL_FreeSurface(s);
		png_image_free(&image);
		return NULL;
	}
	return s;
}

/* ------------------------------------------------------------ framebuffer */

static void video_exit(void)
{
	SM_ConsoleRestore();
}

/* -------------------------------------------------------------- window */

struct SDL_Window
{
	int w, h;
	Uint16 *pixels; /* RGB565, w a line */
};

struct SDL_Renderer
{
	SDL_Window *window;
	Uint8 r, g, b, a;
	SDL_BlendMode blend;
};

static SDL_Window the_window;
static SDL_Renderer the_renderer;

/* The framebuffer's modes: 320 or 640 wide, up to 240 or 480 lines */
static int window_size(SDL_Window *win, int w, int h)
{
	Uint16 *pixels;

	if (w > 640 || h > 480 || (w <= 320 && h > 240) || w <= 0 || h <= 0)
	{
		SM_SetError("no %dx%d mode: 320x240 or 640x480 at most", w, h);
		return -1;
	}
	pixels = calloc((size_t)w * (size_t)h, sizeof(Uint16));
	if (!pixels)
	{
		SM_SetError("out of memory for the screen");
		return -1;
	}
	if (SM_FbSetMode(w <= 320 ? 320 : 640, h, 16) < 0)
	{
		SM_SetError("no %dx%d RGB565 mode", w <= 320 ? 320 : 640, h);
		free(pixels);
		return -1;
	}
	free(win->pixels);
	win->pixels = pixels;
	win->w = w;
	win->h = h;
	return 0;
}

SDL_Window *SDL_CreateWindow(const char *title, int x, int y, int w, int h,
							 Uint32 flags)
{
	(void)title;
	(void)x;
	(void)y;
	(void)flags;
	if (the_window.pixels)
	{
		SM_SetError("there's one window, the screen");
		return NULL;
	}
	if (window_size(&the_window, w, h) < 0)
	{
		video_exit();
		return NULL;
	}
	return &the_window;
}

void SDL_DestroyWindow(SDL_Window *window)
{
	if (!window)
		return;
	free(window->pixels);
	window->pixels = NULL;
	video_exit();
}

Uint32 SDL_GetWindowFlags(SDL_Window *window)
{
	(void)window;
	return SDL_WINDOW_SHOWN | SDL_WINDOW_INPUT_FOCUS | SDL_WINDOW_FULLSCREEN;
}

void SDL_SetWindowIcon(SDL_Window *window, SDL_Surface *icon)
{
	(void)window;
	(void)icon;
}

void SDL_SetWindowSize(SDL_Window *window, int w, int h)
{
	if (window && (window->w != w || window->h != h))
		window_size(window, w, h);
}

int SDL_SetWindowFullscreen(SDL_Window *window, Uint32 flags)
{
	(void)window;
	(void)flags;
	return 0;
}

int SDL_GetWindowDisplayIndex(SDL_Window *window)
{
	(void)window;
	return 0;
}

int SDL_GetDesktopDisplayMode(int displayIndex, SDL_DisplayMode *mode)
{
	(void)displayIndex;
	memset(mode, 0, sizeof(*mode));
	mode->w = 640;
	mode->h = 480;
	mode->refresh_rate = 60;
	return 0;
}

int SDL_ShowCursor(int toggle)
{
	(void)toggle;
	return 0;
}

/* -------------------------------------------------------------- textures */

struct SDL_Texture
{
	int w, h;
	Uint16 *rgb;  /* RGB565 */
	Uint8 *alpha; /* each pixel's; NULL when all are opaque */
	int keyed;    /* every alpha 0 or 255 */
	Uint8 mod_r, mod_g, mod_b, mod_a;
	/* A keyed texture's opaque pixels, a bit each, 16 to a word: bit i of
	 * row y's word k is pixel 16k + i's */
	Uint16 *mask;
	int blocks; /* words a row */
	/* For the plain copies of tiles and sprites (see copy_plain): the
	 * pixels four times over, shifted 0 to 3 pixels along their rows, so
	 * that one of them is aligned as any destination is; and for a keyed
	 * texture each one's mask, laid out alike */
	Uint16 *shifted[4];
	Uint16 *shifted_mask[4];
	int shifted_pitch;		/* pixels a row, a multiple of 4 */
	int shifted_mask_pitch; /* mask words a row */
	/* Each 16 by 16 block's pixels, as a keyed texture's: all clear, all
	 * opaque, or some each (the edge blocks' pixels within the texture) */
	Uint8 *block_kind;
};

enum
{
	BLOCK_CLEAR,
	BLOCK_OPAQUE,
	BLOCK_MIXED
};

static Uint16 rgb565(Uint8 r, Uint8 g, Uint8 b)
{
	return (Uint16)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3);
}

SDL_Renderer *SDL_CreateRenderer(SDL_Window *window, int index, Uint32 flags)
{
	(void)index;
	(void)flags;
	the_renderer.window = window;
	the_renderer.a = 255;
	return &the_renderer;
}

int SDL_GetRendererInfo(SDL_Renderer *renderer, SDL_RendererInfo *info)
{
	(void)renderer;
	memset(info, 0, sizeof(*info));
	info->name = "skinkmax";
	info->max_texture_width = info->max_texture_height = 4096;
	return 0;
}

SDL_Texture *SDL_CreateTextureFromSurface(SDL_Renderer *renderer,
										  SDL_Surface *surface)
{
	SDL_Texture *t;
	int x, y, opaque = 1, keyed = 1;

	(void)renderer;
	if (!surface)
	{
		SM_SetError("no surface");
		return NULL;
	}
	t = calloc(1, sizeof(*t));
	if (!t)
		goto oom;
	t->w = surface->w;
	t->h = surface->h;
	t->mod_r = t->mod_g = t->mod_b = t->mod_a = 255;
	/* 8 spare bytes, for copy_pixels's words */
	t->rgb = malloc((size_t)t->w * (size_t)t->h * sizeof(Uint16) + 8);
	t->alpha = malloc((size_t)t->w * (size_t)t->h);
	if (!t->rgb || !t->alpha)
		goto oom;
	for (y = 0; y < t->h; y++)
	{
		for (x = 0; x < t->w; x++)
		{
			Uint8 r, g, b, a;
			size_t i = (size_t)y * t->w + x;

			get_rgba(surface, x, y, &r, &g, &b, &a);
			t->rgb[i] = rgb565(r, g, b);
			t->alpha[i] = a;
			if (a != 255)
				opaque = 0;
			if (a != 0 && a != 255)
				keyed = 0;
		}
	}
	if (opaque)
	{
		free(t->alpha);
		t->alpha = NULL;
	}
	t->keyed = keyed;
	if (t->alpha && keyed)
	{
		t->blocks = (t->w + 15) / 16;
		t->mask = calloc((size_t)t->h * t->blocks, sizeof(*t->mask));
		if (!t->mask)
			goto oom;
		for (y = 0; y < t->h; y++)
		{
			for (x = 0; x < t->w; x++)
			{
				if (t->alpha[(size_t)y * t->w + x])
					t->mask[(size_t)y * t->blocks + x / 16] |= (Uint16)(1u << (x & 15));
			}
		}
		t->block_kind = malloc((size_t)t->blocks * ((t->h + 15) / 16));
		if (!t->block_kind)
			goto oom;
		for (y = 0; y < t->h; y += 16)
		{
			for (x = 0; x < t->w; x += 16)
			{
				int opaque = 0, clear = 0, yy, xx;

				for (yy = y; yy < y + 16 && yy < t->h; yy++)
				{
					for (xx = x; xx < x + 16 && xx < t->w; xx++)
					{
						if (t->alpha[(size_t)yy * t->w + xx])
							opaque = 1;
						else
							clear = 1;
					}
				}
				t->block_kind[(size_t)(y / 16) * t->blocks + x / 16] =
					clear ? (opaque ? BLOCK_MIXED : BLOCK_CLEAR) : BLOCK_OPAQUE;
			}
		}
	}
	if (!t->alpha || t->mask)
	{
		int k;

		t->shifted_pitch = (t->w + 3 + 3) & ~3;
		t->shifted_mask_pitch = (t->shifted_pitch + 15) / 16;
		for (k = 0; k < 4; k++)
		{
			t->shifted[k] = calloc((size_t)t->h * t->shifted_pitch, sizeof(Uint16));
			if (!t->shifted[k])
				goto oom;
			for (y = 0; y < t->h; y++)
				memcpy(t->shifted[k] + (size_t)y * t->shifted_pitch + k,
					   t->rgb + (size_t)y * t->w, (size_t)t->w * sizeof(Uint16));
			if (!t->mask)
				continue;
			t->shifted_mask[k] = calloc((size_t)t->h * t->shifted_mask_pitch, sizeof(Uint16));
			if (!t->shifted_mask[k])
				goto oom;
			for (y = 0; y < t->h; y++)
			{
				for (x = 0; x < t->w; x++)
				{
					int p = k + x;

					if (t->alpha[(size_t)y * t->w + x])
						t->shifted_mask[k][(size_t)y * t->shifted_mask_pitch + p / 16] |=
							(Uint16)(1u << (p & 15));
				}
			}
		}
	}
	return t;

oom:
	if (t)
	{
		free(t->rgb);
		free(t->alpha);
		free(t->mask);
		free(t->block_kind);
		for (int k = 0; k < 4; k++)
		{
			free(t->shifted[k]);
			free(t->shifted_mask[k]);
		}
		free(t);
	}
	SM_SetError("out of memory for a texture");
	return NULL;
}

void SDL_DestroyTexture(SDL_Texture *texture)
{
	if (!texture)
		return;
	free(texture->rgb);
	free(texture->alpha);
	free(texture->mask);
	free(texture->block_kind);
	for (int k = 0; k < 4; k++)
	{
		free(texture->shifted[k]);
		free(texture->shifted_mask[k]);
	}
	free(texture);
}

int SDL_SetTextureColorMod(SDL_Texture *texture, Uint8 r, Uint8 g, Uint8 b)
{
	if (!texture)
		return -1;
	texture->mod_r = r;
	texture->mod_g = g;
	texture->mod_b = b;
	return 0;
}

int SDL_SetTextureAlphaMod(SDL_Texture *texture, Uint8 alpha)
{
	if (!texture)
		return -1;
	texture->mod_a = alpha;
	return 0;
}

/* Four pixels, or two, read or written as one */
typedef Uint64 __attribute__((may_alias)) Pixels4;
typedef Uint32 __attribute__((may_alias)) Pixels2;

/* r, within the window, filled with c: four pixels a store, between the
 * ends */
static void fill(SDL_Window *win, SDL_Rect r, Uint16 c)
{
	Uint64 c4 = c * 0x0001000100010001ull;
	int y;

	for (y = r.y; y < r.y + r.h; y++)
	{
		Uint16 *p = win->pixels + (size_t)y * win->w + r.x;
		int n = r.w;

		while (n && ((uintptr_t)p & 7))
		{
			*p++ = c;
			n--;
		}
		for (; n >= 4; n -= 4, p += 4)
			*(Pixels4 *)p = c4;
		while (n--)
			*p++ = c;
	}
}

/* An opaque fill of the whole window, held back: a frame's clears one
 * after another are one, and none is done where opaque copies (a
 * backdrop's) cover it. Each row's pixels from clear_done[row] on are
 * still to be filled: the ones before, from the left, are covered */
static int clear_pending;
static Uint16 clear_colour;
static int clear_done[480];

static void clear_start(SDL_Window *win, Uint16 c)
{
	int y;

	clear_pending = 1;
	clear_colour = c;
	for (y = 0; y < win->h; y++)
		clear_done[y] = 0;
}

/* Rows y0 up to y1 cleared where they're still to be */
static void clear_rows(SDL_Window *win, int y0, int y1)
{
	int y;

	if (!clear_pending)
		return;
	for (y = y0; y < y1; y++)
	{
		if (clear_done[y] < win->w)
			fill(win, (SDL_Rect){ clear_done[y], y, win->w - clear_done[y], 1 },
				 clear_colour);
		clear_done[y] = win->w;
	}
}

/* Columns x0 up to x1 of rows y0 up to y1 about to be covered opaquely:
 * a row's clear put off further when they carry on from its covered
 * columns, done first when not */
static void clear_cover(SDL_Window *win, int x0, int x1, int y0, int y1)
{
	int y;

	if (!clear_pending)
		return;
	for (y = y0; y < y1; y++)
	{
		if (x0 > clear_done[y])
			clear_rows(win, y, y + 1);
		else if (x1 > clear_done[y])
			clear_done[y] = x1;
	}
}

static void flush_clear(SDL_Window *win)
{
	if (win->pixels)
		clear_rows(win, 0, win->h);
	clear_pending = 0;
}

/* src over dst, a of 255 */
static inline Uint16 blend565(Uint16 src, Uint16 dst, unsigned a)
{
	Uint32 s = (src | (Uint32)src << 16) & 0x07e0f81f;
	Uint32 d = (dst | (Uint32)dst << 16) & 0x07e0f81f;
	Uint32 a5 = (a + 4) >> 3;

	d = (d + (((s - d) * a5) >> 5)) & 0x07e0f81f;
	return (Uint16)(d | d >> 16);
}

/* x / 255, rounded down, for x up to 65534 */
static inline unsigned div255(unsigned x)
{
	return (x + 1 + (x >> 8)) >> 8;
}

static inline Uint16 modulate565(Uint16 c, unsigned r, unsigned g, unsigned b)
{
	unsigned cr = div255((c >> 11) * r), cg = div255(((c >> 5) & 63) * g),
			 cb = div255((c & 31) * b);

	return (Uint16)(cr << 11 | cg << 5 | cb);
}

/* One pixel of t, at index i, onto *d, as SDL's renderer copies it */
static inline void put_texel(const SDL_Texture *t, size_t i, Uint16 *d,
							 int modulated)
{
	unsigned a = t->alpha ? t->alpha[i] : 255;
	Uint16 c = t->rgb[i];

	if (modulated)
	{
		a = div255(a * t->mod_a);
		c = modulate565(c, t->mod_r, t->mod_g, t->mod_b);
	}
	if (a == 255)
		*d = c;
	else if (a)
		*d = blend565(c, *d, a);
}

/* n pixels from `from` to `to`, four a store once `to` is aligned. When
 * `from` isn't aligned alike its aligned words are shifted into place, as
 * RISC-V may trap a load that isn't aligned: those words stay within
 * the 8 bytes holding a pixel copied, and a texture's pixels have 8 spare
 * bytes after them */
static inline __attribute__((always_inline)) void
copy_pixels(Uint16 *to, const Uint16 *from, int n)
{
	/* Stores are what cost: up to `to`'s alignment, and after the last
	 * four, two pixels a store where two fit */
	if (n > 0 && ((uintptr_t)to & 2))
	{
		*to++ = *from++;
		n--;
	}
	if (n >= 2 && ((uintptr_t)to & 4))
	{
		*(Pixels2 *)to = (Uint32)from[0] | (Uint32)from[1] << 16;
		to += 2;
		from += 2;
		n -= 2;
	}
	if (n >= 4)
	{
		unsigned off = (unsigned)((uintptr_t)from & 7);

		if (!off)
		{
			for (; n >= 4; n -= 4, to += 4, from += 4)
				*(Pixels4 *)to = *(const Pixels4 *)from;
		}
		else
		{
			const Pixels4 *w = (const Pixels4 *)(from - off / 2);
			unsigned lo = off * 8, hi = 64 - lo;
			Uint64 cur = *w++;

			for (; n >= 4; n -= 4, to += 4, from += 4)
			{
				Uint64 next = *w++;

				*(Pixels4 *)to = cur >> lo | next << hi;
				cur = next;
			}
		}
	}
	if (n >= 2)
	{
		*(Pixels2 *)to = (Uint32)from[0] | (Uint32)from[1] << 16;
		to += 2;
		from += 2;
		n -= 2;
	}
	if (n > 0)
		*to = *from;
}

/* n opaque pixels from `from` on, to `to` and on by step (1, or -1 when
 * mirrored), with t's colour and alpha modulation */
static inline __attribute__((always_inline)) void
copy_span(const SDL_Texture *t, const Uint16 *from, int n, Uint16 *to, int step)
{
	int tinted = t->mod_r != 255 || t->mod_g != 255 || t->mod_b != 255;
	unsigned a = t->mod_a;
	int i;

	if (!tinted && a == 255)
	{
		if (step == 1)
			copy_pixels(to, from, n);
		else
		{
			for (i = 0; i < n; i++)
				to[-i] = from[i];
		}
		return;
	}
	if (!a)
		return;
	/* Each case its own loop, not tested each pixel */
	if (!tinted)
	{
		for (i = 0; i < n; i++, to += step)
			*to = blend565(from[i], *to, a);
	}
	else
	{
		unsigned r = t->mod_r, g = t->mod_g, b = t->mod_b;

		if (a == 255)
		{
			for (i = 0; i < n; i++, to += step)
				*to = modulate565(from[i], r, g, b);
		}
		else
		{
			for (i = 0; i < n; i++, to += step)
				*to = blend565(modulate565(from[i], r, g, b), *to, a);
		}
	}
}

/* Columns lo up to hi of t's row sy, column lo's pixel to `to`, and on
 * by step */
static inline __attribute__((always_inline)) void
copy_row(const SDL_Texture *t, int sy, int lo, int hi, Uint16 *to, int step,
		 int modulated)
{
	size_t row = (size_t)sy * t->w;
	int x;

	if (t->mask)
	{
		/* Keyed: its opaque pixels, from the mask 16 at a time, copied as
		 * spans, which go on across words */
		const Uint16 *m = t->mask + (size_t)sy * t->blocks;
		const Uint16 *rgb = t->rgb + row;
		int x = lo, start = -1;

		while (x < hi)
		{
			int bit = x & 15, n = hi - x < 16 - bit ? hi - x : 16 - bit;
			unsigned all = (1u << n) - 1, bits = (unsigned)(m[x >> 4] >> bit) & all;

			if (bits == all || (!bits && start < 0))
			{
				if (bits && start < 0)
					start = x;
				x += n;
				continue;
			}
			for (; n; n--, x++, bits >>= 1)
			{
				if (bits & 1)
				{
					if (start < 0)
						start = x;
				}
				else if (start >= 0)
				{
					copy_span(t, rgb + start, x - start, to + (start - lo) * step, step);
					start = -1;
				}
			}
		}
		if (start >= 0)
			copy_span(t, rgb + start, hi - start, to + (start - lo) * step, step);
	}
	else if (!t->alpha)
		copy_span(t, t->rgb + row + lo, hi - lo, to, step);
	else
	{
		for (x = lo; x < hi; x++, to += step)
			put_texel(t, row + (size_t)x, to, modulated);
	}
}

/* A 4-bit mask, a bit a pixel, as a 64-bit one, 16 bits a pixel */
static const Uint64 mask4[16] = {
	0x0000000000000000ull, 0x000000000000ffffull, 0x00000000ffff0000ull,
	0x00000000ffffffffull, 0x0000ffff00000000ull, 0x0000ffff0000ffffull,
	0x0000ffffffff0000ull, 0x0000ffffffffffffull, 0xffff000000000000ull,
	0xffff00000000ffffull, 0xffff0000ffff0000ull, 0xffff0000ffffffffull,
	0xffffffff00000000ull, 0xffffffff0000ffffull, 0xffffffffffff0000ull,
	0xffffffffffffffffull,
};

/* n pixels from `from` to `to`, aligned alike, those whose bits are set in
 * m from bit p on (m, a row's mask words; `from`, its pixel p): four at a
 * time once aligned, each four stored, merged into what's there, or left
 * as their bits say */
static inline __attribute__((always_inline)) void
copy_masked(Uint16 *to, const Uint16 *from, const Uint16 *m, int p, int n)
{
	for (; n > 0 && ((uintptr_t)to & 7); n--, p++, to++, from++)
	{
		if ((m[p >> 4] >> (p & 15)) & 1)
			*to = *from;
	}
	for (; n >= 4; n -= 4, p += 4, to += 4, from += 4)
	{
		unsigned bits = (m[p >> 4] >> (p & 15)) & 15;

		if (bits == 15)
			*(Pixels4 *)to = *(const Pixels4 *)from;
		else if (bits)
		{
			Uint64 keep = mask4[bits];

			*(Pixels4 *)to = (*(Pixels4 *)to & ~keep) | (*(const Pixels4 *)from & keep);
		}
	}
	for (; n > 0; n--, p++, to++, from++)
	{
		if ((m[p >> 4] >> (p & 15)) & 1)
			*to = *from;
	}
}

/* The common copy, of tiles and sprites: one to one, not mirrored or
 * modulated, from a texture opaque or keyed. w by h pixels from column sx
 * of row sy on, to `to`, pitch pixels a row (a multiple of 4).
 *
 * From the shifted pixels aligned as `to` is, so every load and store
 * of four is aligned; and a 16 row band of blocks at a time: skipped
 * when they're all clear, copied whole when they're all opaque, through
 * their mask when not */
static void __attribute__((noinline))
copy_plain(const SDL_Texture *t, int sx, int sy, int w, int h, Uint16 *to,
		   int pitch)
{
	int k = (int)(((uintptr_t)to >> 1) - (uintptr_t)sx) & 3;
	int sp = t->shifted_pitch, y = sy, end = sy + h;
	const Uint16 *from = t->shifted[k] + (size_t)sy * sp + k + sx;

	if (!t->mask)
	{
		for (; y < end; y++, from += sp, to += pitch)
			copy_pixels(to, from, w);
		return;
	}
	while (y < end)
	{
		int band_end = ((y >> 4) + 1) << 4, kind = -1, bx;
		const Uint8 *kinds = t->block_kind + (size_t)(y >> 4) * t->blocks;

		if (band_end > end)
			band_end = end;
		for (bx = sx >> 4; bx <= (sx + w - 1) >> 4; bx++)
		{
			if (kind < 0)
				kind = kinds[bx];
			else if (kind != kinds[bx])
				kind = BLOCK_MIXED;
		}
		if (kind == BLOCK_OPAQUE)
		{
			for (; y < band_end; y++, from += sp, to += pitch)
				copy_pixels(to, from, w);
		}
		else if (kind == BLOCK_MIXED)
		{
			const Uint16 *m = t->shifted_mask[k] + (size_t)y * t->shifted_mask_pitch;

			for (; y < band_end; y++, from += sp, to += pitch, m += t->shifted_mask_pitch)
				copy_masked(to, from, m, k + sx, w);
		}
		else
		{
			from += (size_t)(band_end - y) * sp;
			to += (size_t)(band_end - y) * pitch;
			y = band_end;
		}
	}
}

static int copy(SDL_Renderer *renderer, SDL_Texture *t, const SDL_Rect *srcrect,
				const SDL_Rect *dstrect, int mirrored)
{
	SDL_Window *win = renderer->window;
	SDL_Rect s, d;
	int modulated, x0, y0, x1, y1, y;

	if (!t || !win || !win->pixels)
		return -1;
	s = srcrect ? *srcrect : (SDL_Rect){ 0, 0, t->w, t->h };
	d = dstrect ? *dstrect : (SDL_Rect){ 0, 0, win->w, win->h };
	modulated = t->mod_r != 255 || t->mod_g != 255 || t->mod_b != 255 ||
				t->mod_a != 255;
	/* The source within the texture, as SDL clips it, keeping the
	 * destination: what's left of the source is stretched over it */
	if (!clip_rect(&s, t->w, t->h) || d.w <= 0 || d.h <= 0)
		return 0;

	/* The destination clipped to the window */
	x0 = d.x < 0 ? -d.x : 0;
	y0 = d.y < 0 ? -d.y : 0;
	x1 = d.x + d.w > win->w ? win->w - d.x : d.w;
	y1 = d.y + d.h > win->h ? win->h - d.y : d.h;
	if (x0 >= x1 || y0 >= y1)
		return 0;

	if (s.w == d.w && s.h == d.h && !modulated && !t->alpha)
		clear_cover(win, d.x + x0, d.x + x1, d.y + y0, d.y + y1);
	else
		clear_rows(win, d.y + y0, d.y + y1);
	if (s.w == d.w && s.h == d.h && !modulated && !mirrored &&
		(t->mask || !t->alpha))
	{
		copy_plain(t, s.x + x0, s.y + y0, x1 - x0, y1 - y0,
				   win->pixels + (size_t)(d.y + y0) * win->w + d.x + x0, win->w);
		return 0;
	}
	for (y = y0; y < y1; y++)
	{
		Uint16 *to = win->pixels + (size_t)(d.y + y) * win->w + d.x;
		/* Each destination row's nearest in the source */
		int sy = s.y + (s.h == d.h ? y : (int)((long)y * s.h / d.h));

		if (s.w == d.w)
		{
			/* Columns one to one (from the right, mirrored) */
			if (mirrored)
				copy_row(t, sy, s.x + s.w - x1, s.x + s.w - x0, to + x1 - 1, -1,
						 modulated);
			else
				copy_row(t, sy, s.x + x0, s.x + x1, to + x0, 1, modulated);
		}
		else
		{
			/* Each destination column's nearest, x * s.w / d.w, kept as a
			 * quotient and remainder stepped along */
			size_t row = (size_t)sy * t->w + s.x;
			long num = (long)x0 * s.w;
			int q = (int)(num / d.w), r = (int)(num % d.w);
			int dq = s.w / d.w, dr = s.w % d.w, x;

			for (x = x0; x < x1; x++)
			{
				put_texel(t, row + (size_t)(mirrored ? s.w - 1 - q : q), to + x, modulated);
				q += dq;
				r += dr;
				if (r >= d.w)
				{
					r -= d.w;
					q++;
				}
			}
		}
	}
	return 0;
}

int SDL_RenderCopy(SDL_Renderer *renderer, SDL_Texture *texture,
				   const SDL_Rect *srcrect, const SDL_Rect *dstrect)
{
	return copy(renderer, texture, srcrect, dstrect, 0);
}

int SDL_RenderCopyEx(SDL_Renderer *renderer, SDL_Texture *texture,
					 const SDL_Rect *srcrect, const SDL_Rect *dstrect,
					 const double angle, const SDL_Point *center,
					 const SDL_RendererFlip flip)
{
	(void)angle;
	(void)center;
	return copy(renderer, texture, srcrect, dstrect, (flip & SDL_FLIP_HORIZONTAL) != 0);
}

int SDL_SetRenderDrawColor(SDL_Renderer *renderer, Uint8 r, Uint8 g, Uint8 b,
						   Uint8 a)
{
	renderer->r = r;
	renderer->g = g;
	renderer->b = b;
	renderer->a = a;
	return 0;
}

int SDL_SetRenderDrawBlendMode(SDL_Renderer *renderer, SDL_BlendMode blendMode)
{
	renderer->blend = blendMode;
	return 0;
}

int SDL_RenderFillRect(SDL_Renderer *renderer, const SDL_Rect *rect)
{
	SDL_Window *win = renderer->window;
	SDL_Rect r = rect ? *rect : (SDL_Rect){ 0, 0, win->w, win->h };
	Uint16 c = rgb565(renderer->r, renderer->g, renderer->b);
	int blend = renderer->blend == SDL_BLENDMODE_BLEND && renderer->a != 255;
	int x, y;

	if (!clip_rect(&r, win->w, win->h))
		return 0;
	if (!blend && r.w == win->w && r.h == win->h)
	{
		clear_start(win, c);
		return 0;
	}
	clear_rows(win, r.y, r.y + r.h);
	if (!blend)
	{
		fill(win, r, c);
		return 0;
	}
	for (y = r.y; y < r.y + r.h; y++)
	{
		Uint16 *p = win->pixels + (size_t)y * win->w;

		for (x = r.x; x < r.x + r.w; x++)
			p[x] = blend565(c, p[x], renderer->a);
	}
	return 0;
}

int SDL_RenderFillRects(SDL_Renderer *renderer, const SDL_Rect *rects, int count)
{
	int i;

	for (i = 0; i < count; i++)
		SDL_RenderFillRect(renderer, &rects[i]);
	return 0;
}

int SDL_RenderDrawLine(SDL_Renderer *renderer, int x1, int y1, int x2, int y2)
{
	int dx = abs(x2 - x1), dy = -abs(y2 - y1);
	int sx = x1 < x2 ? 1 : -1, sy = y1 < y2 ? 1 : -1, err = dx + dy;

	for (;;)
	{
		SDL_Rect p = { x1, y1, 1, 1 };

		SDL_RenderFillRect(renderer, &p);
		if (x1 == x2 && y1 == y2)
			break;
		if (2 * err >= dy)
		{
			err += dy;
			x1 += sx;
		}
		if (2 * err <= dx)
		{
			err += dx;
			y1 += sy;
		}
	}
	return 0;
}

void SDL_RenderGetViewport(SDL_Renderer *renderer, SDL_Rect *rect)
{
	*rect = (SDL_Rect){ 0, 0, renderer->window->w, renderer->window->h };
}

int SDL_RenderReadPixels(SDL_Renderer *renderer, const SDL_Rect *rect,
						 Uint32 format, void *pixels, int pitch)
{
	SDL_Window *win = renderer->window;
	SDL_Rect r = rect ? *rect : (SDL_Rect){ 0, 0, win->w, win->h };
	int x, y;

	(void)format;
	if (!clip_rect(&r, win->w, win->h))
		return 0;
	flush_clear(win);
	for (y = 0; y < r.h; y++)
	{
		const Uint16 *from = win->pixels + (size_t)(r.y + y) * win->w + r.x;
		Uint8 *to = (Uint8 *)pixels + (size_t)y * pitch;

		for (x = 0; x < r.w; x++)
		{
			unsigned c = from[x], r5 = c >> 11, g6 = (c >> 5) & 63, b5 = c & 31;

			to[x * 3] = (Uint8)(r5 << 3 | r5 >> 2);
			to[x * 3 + 1] = (Uint8)(g6 << 2 | g6 >> 4);
			to[x * 3 + 2] = (Uint8)(b5 << 3 | b5 >> 2);
		}
	}
	return 0;
}

/* The picture into the page not shown, in 64-bit words, then shown */
void SDL_RenderPresent(SDL_Renderer *renderer)
{
	SDL_Window *win = renderer->window;
	Uint8 *page;
	int y, x, words, pitch;

	if (!win->pixels || !(page = SM_FbBackPage(&pitch)))
		return;
	flush_clear(win);
	words = win->w * 2 / 8;
	for (y = 0; y < win->h; y++)
	{
		const Uint64 *from = (const Uint64 *)(win->pixels + (size_t)y * win->w);
		volatile Uint64 *to = (volatile Uint64 *)(page + (size_t)y * pitch);

		for (x = 0; x < words; x++)
			to[x] = from[x];
	}
	SM_FbFlip();
}
