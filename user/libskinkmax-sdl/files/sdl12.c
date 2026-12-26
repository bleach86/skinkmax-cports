/*
 * libskinkmax-sdl12: SDL 1.2's calls on libskinkmax, over the core the
 * SDL 2 and SDL 3 ones share, with SDL 1.2's own headers (sdl12-compat's,
 * include12/). Unlike those two it has the video, as SDL 1.2's surfaces
 * are its API:
 *
 *   surfaces : 8 bits through a palette, 16 (RGB565) or 32 in masks;
 *              blitted as SDL 1.2 blits (SDL_SetAlpha's table: per-pixel
 *              alpha, per-surface alpha, colour keys; a palette mapped
 *              onto another by the nearest colour). A 32-bit surface with
 *              an alpha channel blitted onto RGB565 keeps its pixels in
 *              RGB565 and its alpha beside them, by runs, made again after
 *              it's locked or drawn into
 *   screen   : the framebuffer's mode nearest the size (320 or 640
 *              across) in the depth asked for (0: 16), in memory, copied
 *              to the framebuffer's page not shown and that shown at
 *              SDL_Flip and SDL_UpdateRect
 *   events   : the keyboard's, as SDL 1.2's keys (the core's scancodes)
 *              with their characters when SDL_EnableUNICODE asks; the
 *              console's repeats only when SDL_EnableKeyRepeat asks
 *   time     : the core's
 *
 * Not here yet: the mouse, the joysticks, the sound, SDL's threads and
 * timers, OpenGL.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#include "core.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "include12/SDL/SDL.h"

/* ----------------------------------------------------------------- basics */

void SDL_SetError(const char *fmt, ...)
{
	char buf[256];
	va_list ap;

	va_start(ap, fmt);
	vsnprintf(buf, sizeof(buf), fmt, ap);
	va_end(ap);
	smsdl_set_error("%s", buf);
}

char *SDL_GetError(void)
{
	return (char *)smsdl_error();
}

void SDL_ClearError(void)
{
	smsdl_clear_error();
}

static Uint32 s_inited;

int SDL_Init(Uint32 flags)
{
	return SDL_InitSubSystem(flags);
}

int SDL_InitSubSystem(Uint32 flags)
{
	/* the mouse isn't SDL 1.2's here yet: not opened */
	smsdl_init(0);
	s_inited |= flags & (SDL_INIT_TIMER | SDL_INIT_VIDEO);
	if (flags & ~(SDL_INIT_TIMER | SDL_INIT_VIDEO | SDL_INIT_NOPARACHUTE |
				  SDL_INIT_EVENTTHREAD))
	{
		SDL_SetError("only the video and the timer");
		return -1;
	}
	return 0;
}

void SDL_QuitSubSystem(Uint32 flags)
{
	s_inited &= ~flags;
}

Uint32 SDL_WasInit(Uint32 flags)
{
	return s_inited & (flags ? flags : SDL_INIT_EVERYTHING);
}

void SDL_Quit(void)
{
	s_inited = 0;
	smsdl_quit();
}

Uint32 SDL_GetTicks(void)
{
	return (Uint32)smsdl_ticks_ms();
}

void SDL_Delay(Uint32 ms)
{
	SM_Sleep((int)ms);
}

/* ---------------------------------------------------------------- formats */

/* A 32-bit surface's alpha channel in RGB565, for blits onto RGB565: the
   pixels, their alpha, and each row's runs of pixels that aren't clear
   (row y's from first[y] to first[y + 1]), remade when stale */
struct run
{
	Uint16 x, n;
	Uint8 opaque;
};

struct private_hwdata
{
	Uint16 *rgb;
	Uint8 *alpha;
	struct run *runs;
	int *first;
	int stale;
};

static void mask_bits(Uint32 mask, Uint8 *shift, Uint8 *loss)
{
	int s = 0, n = 0;

	if (mask)
	{
		while (!(mask & (1u << s)))
			s++;
		while (s + n < 32 && (mask & (1u << (s + n))))
			n++;
	}
	*shift = (Uint8)s;
	*loss = (Uint8)(8 - n);
}

/* SDL 1.2's SDL_AllocFormat: an 8-bit one with a palette of 256, black */
static SDL_PixelFormat *new_format(int depth, Uint32 Rmask, Uint32 Gmask,
								   Uint32 Bmask, Uint32 Amask)
{
	SDL_PixelFormat *f = calloc(1, sizeof(*f));

	if (!f)
		return NULL;
	f->BitsPerPixel = (Uint8)depth;
	f->BytesPerPixel = (Uint8)((depth + 7) / 8);
	f->alpha = SDL_ALPHA_OPAQUE;
	if (depth == 8)
	{
		f->palette = calloc(1, sizeof(*f->palette));
		if (f->palette)
			f->palette->colors = calloc(256, sizeof(SDL_Color));
		if (!f->palette || !f->palette->colors)
		{
			if (f->palette)
				free(f->palette);
			free(f);
			return NULL;
		}
		f->palette->ncolors = 256;
		f->Rloss = f->Gloss = f->Bloss = f->Aloss = 8;
		return f;
	}
	if (!Rmask && !Gmask && !Bmask)
	{
		if (depth == 16)
		{
			Rmask = 0xf800;
			Gmask = 0x07e0;
			Bmask = 0x001f;
		}
		else
		{
			Rmask = 0x00ff0000;
			Gmask = 0x0000ff00;
			Bmask = 0x000000ff;
		}
	}
	f->Rmask = Rmask;
	f->Gmask = Gmask;
	f->Bmask = Bmask;
	f->Amask = Amask;
	mask_bits(Rmask, &f->Rshift, &f->Rloss);
	mask_bits(Gmask, &f->Gshift, &f->Gloss);
	mask_bits(Bmask, &f->Bshift, &f->Bloss);
	mask_bits(Amask, &f->Ashift, &f->Aloss);
	if (!Amask)
		f->Aloss = 8;
	return f;
}

static void free_format(SDL_PixelFormat *f)
{
	if (!f)
		return;
	if (f->palette)
	{
		free(f->palette->colors);
		free(f->palette);
	}
	free(f);
}

static int is_rgb565(const SDL_PixelFormat *f)
{
	return f->BytesPerPixel == 2 && f->Rmask == 0xf800 &&
		   f->Gmask == 0x07e0 && f->Bmask == 0x001f;
}

static int same_masks(const SDL_PixelFormat *a, const SDL_PixelFormat *b)
{
	return a->BytesPerPixel == b->BytesPerPixel && a->Rmask == b->Rmask &&
		   a->Gmask == b->Gmask && a->Bmask == b->Bmask;
}

static int same_palette(const SDL_Palette *a, const SDL_Palette *b)
{
	if (a == b)
		return 1;
	if (!a || !b || a->ncolors != b->ncolors)
		return 0;
	return !memcmp(a->colors, b->colors, (size_t)a->ncolors * sizeof(SDL_Color));
}

/* SDL 1.2's SDL_FindColor: the nearest, by the sum of the squares */
static Uint8 find_colour(const SDL_Palette *p, Uint8 r, Uint8 g, Uint8 b)
{
	unsigned best = ~0u;
	int i, pixel = 0;

	for (i = 0; i < p->ncolors; i++)
	{
		int dr = p->colors[i].r - r, dg = p->colors[i].g - g,
			db = p->colors[i].b - b;
		unsigned d = (unsigned)(dr * dr + dg * dg + db * db);

		if (d < best)
		{
			pixel = i;
			if (!d)
				break;
			best = d;
		}
	}
	return (Uint8)pixel;
}

Uint32 SDL_MapRGBA(const SDL_PixelFormat *const format, const Uint8 r,
				   const Uint8 g, const Uint8 b, const Uint8 a)
{
	const SDL_PixelFormat *f = format;

	if (f->palette)
		return find_colour(f->palette, r, g, b);
	return (Uint32)(r >> f->Rloss) << f->Rshift |
		   (Uint32)(g >> f->Gloss) << f->Gshift |
		   (Uint32)(b >> f->Bloss) << f->Bshift |
		   ((Uint32)(a >> f->Aloss) << f->Ashift & f->Amask);
}

Uint32 SDL_MapRGB(const SDL_PixelFormat *const format, const Uint8 r,
				  const Uint8 g, const Uint8 b)
{
	return SDL_MapRGBA(format, r, g, b, SDL_ALPHA_OPAQUE);
}

static Uint8 component(Uint32 pixel, Uint32 mask, int shift, int loss)
{
	unsigned v = (pixel & mask) >> shift;

	/* widened as SDL 1.2 widens: the top bits repeated */
	v <<= loss;
	return (Uint8)(v | v >> (8 - loss));
}

void SDL_GetRGBA(Uint32 pixel, const SDL_PixelFormat *const fmt, Uint8 *r,
				 Uint8 *g, Uint8 *b, Uint8 *a)
{
	if (fmt->palette)
	{
		const SDL_Color *c = &fmt->palette->colors[pixel & 0xff];

		*r = c->r;
		*g = c->g;
		*b = c->b;
		*a = SDL_ALPHA_OPAQUE;
		return;
	}
	*r = component(pixel, fmt->Rmask, fmt->Rshift, fmt->Rloss);
	*g = component(pixel, fmt->Gmask, fmt->Gshift, fmt->Gloss);
	*b = component(pixel, fmt->Bmask, fmt->Bshift, fmt->Bloss);
	*a = fmt->Amask ? component(pixel, fmt->Amask, fmt->Ashift, fmt->Aloss)
					: SDL_ALPHA_OPAQUE;
}

void SDL_GetRGB(Uint32 pixel, const SDL_PixelFormat *const fmt, Uint8 *r,
				Uint8 *g, Uint8 *b)
{
	Uint8 a;

	SDL_GetRGBA(pixel, fmt, r, g, b, &a);
}

static Uint32 get_pixel(const SDL_Surface *s, int x, int y)
{
	const Uint8 *p = (const Uint8 *)s->pixels + y * s->pitch +
					 x * s->format->BytesPerPixel;

	switch (s->format->BytesPerPixel)
	{
	case 1:
		return *p;
	case 2:
		return *(const Uint16 *)p;
	default:
		return *(const Uint32 *)p;
	}
}

static void put_pixel(SDL_Surface *s, int x, int y, Uint32 pixel)
{
	Uint8 *p = (Uint8 *)s->pixels + y * s->pitch +
			   x * s->format->BytesPerPixel;

	switch (s->format->BytesPerPixel)
	{
	case 1:
		*p = (Uint8)pixel;
		break;
	case 2:
		*(Uint16 *)p = (Uint16)pixel;
		break;
	default:
		*(Uint32 *)p = pixel;
	}
}

/* --------------------------------------------------------------- surfaces */

static SDL_Surface *s_screen;

static void stale(SDL_Surface *s)
{
	if (s->hwdata)
		s->hwdata->stale = 1;
}

SDL_Surface *SDL_CreateRGBSurface(Uint32 flags, int width, int height,
								  int depth, Uint32 Rmask, Uint32 Gmask,
								  Uint32 Bmask, Uint32 Amask)
{
	SDL_Surface *s;

	(void)flags;
	if ((depth != 8 && depth != 16 && depth != 32) || width < 0 ||
		height < 0)
	{
		SDL_SetError("only 8-, 16- and 32-bit surfaces, not %d", depth);
		return NULL;
	}
	s = calloc(1, sizeof(*s));
	if (!s)
		goto fail;
	s->format = new_format(depth, Rmask, Gmask, Bmask, Amask);
	if (!s->format)
		goto fail;
	/* a pitch a multiple of 4, as SDL 1.2's */
	s->pitch = (Uint16)((width * (depth / 8) + 3) & ~3);
	s->pixels = calloc(1, (size_t)s->pitch * (height ? height : 1));
	if (!s->pixels)
		goto fail;
	s->w = width;
	s->h = height;
	s->flags = SDL_SWSURFACE;
	if (Amask)
		s->flags |= SDL_SRCALPHA;
	s->clip_rect.w = (Uint16)width;
	s->clip_rect.h = (Uint16)height;
	s->refcount = 1;
	return s;
fail:
	if (s)
		free_format(s->format);
	free(s);
	SDL_SetError("out of memory");
	return NULL;
}


SDL_Surface *SDL_CreateRGBSurfaceFrom(void *pixels, int width, int height,
									  int depth, int pitch, Uint32 Rmask,
									  Uint32 Gmask, Uint32 Bmask,
									  Uint32 Amask)
{
	SDL_Surface *s = SDL_CreateRGBSurface(0, 0, 0, depth, Rmask, Gmask,
										  Bmask, Amask);

	if (!s)
		return NULL;
	free(s->pixels);
	s->flags |= SDL_PREALLOC;
	s->pixels = pixels;
	s->w = width;
	s->h = height;
	s->pitch = (Uint16)pitch;
	s->clip_rect.w = (Uint16)width;
	s->clip_rect.h = (Uint16)height;
	return s;
}

void SDL_FreeSurface(SDL_Surface *surface)
{
	if (!surface || surface == s_screen || --surface->refcount > 0)
		return;
	if (surface->hwdata)
	{
		free(surface->hwdata->rgb);
		free(surface->hwdata->alpha);
		free(surface->hwdata->runs);
		free(surface->hwdata->first);
		free(surface->hwdata);
	}
	if (!(surface->flags & SDL_PREALLOC))
		free(surface->pixels);
	free_format(surface->format);
	free(surface);
}

int SDL_LockSurface(SDL_Surface *surface)
{
	surface->locked++;
	stale(surface);
	return 0;
}

void SDL_UnlockSurface(SDL_Surface *surface)
{
	if (surface->locked)
		surface->locked--;
}

int SDL_SetColorKey(SDL_Surface *surface, Uint32 flag, Uint32 key)
{
	if (flag & SDL_SRCCOLORKEY)
	{
		surface->flags |= SDL_SRCCOLORKEY;
		surface->format->colorkey = key;
	}
	else
	{
		surface->flags &= ~SDL_SRCCOLORKEY;
		surface->format->colorkey = 0;
	}
	return 0;
}

int SDL_SetAlpha(SDL_Surface *surface, Uint32 flag, Uint8 alpha)
{
	if (flag & SDL_SRCALPHA)
	{
		surface->flags |= SDL_SRCALPHA;
		surface->format->alpha = alpha;
	}
	else
	{
		surface->flags &= ~SDL_SRCALPHA;
		surface->format->alpha = SDL_ALPHA_OPAQUE;
	}
	return 0;
}

SDL_bool SDL_SetClipRect(SDL_Surface *surface, const SDL_Rect *rect)
{
	SDL_Rect r = {0, 0, (Uint16)surface->w, (Uint16)surface->h};

	if (rect)
	{
		int x0 = rect->x > 0 ? rect->x : 0;
		int y0 = rect->y > 0 ? rect->y : 0;
		int x1 = rect->x + rect->w < surface->w ? rect->x + rect->w
												: surface->w;
		int y1 = rect->y + rect->h < surface->h ? rect->y + rect->h
												: surface->h;

		r.x = (Sint16)x0;
		r.y = (Sint16)y0;
		r.w = (Uint16)(x1 > x0 ? x1 - x0 : 0);
		r.h = (Uint16)(y1 > y0 ? y1 - y0 : 0);
	}
	surface->clip_rect = r;
	return r.w && r.h ? SDL_TRUE : SDL_FALSE;
}

void SDL_GetClipRect(SDL_Surface *surface, SDL_Rect *rect)
{
	if (rect)
		*rect = surface->clip_rect;
}

static void show_palette(void);

int SDL_SetPalette(SDL_Surface *surface, int flags, SDL_Color *colors,
				   int firstcolor, int ncolors)
{
	SDL_Palette *p = surface->format->palette;

	(void)flags;
	if (!p)
		return 0;
	if (firstcolor < 0)
		return 0;
	if (firstcolor + ncolors > p->ncolors)
		ncolors = p->ncolors - firstcolor;
	if (ncolors <= 0)
		return 0;
	memcpy(p->colors + firstcolor, colors, (size_t)ncolors * sizeof(*colors));
	if (surface == s_screen)
		show_palette();
	return 1;
}

int SDL_SetColors(SDL_Surface *surface, SDL_Color *colors, int firstcolor,
				  int ncolors)
{
	return SDL_SetPalette(surface, SDL_LOGPAL | SDL_PHYSPAL, colors,
						  firstcolor, ncolors);
}

/* The rectangle inside w x h: 0 if nothing's left */
static int clip(SDL_Rect *r, int w, int h)
{
	int x0 = r->x, y0 = r->y, x1 = r->x + r->w, y1 = r->y + r->h;

	if (x0 < 0)
		x0 = 0;
	if (y0 < 0)
		y0 = 0;
	if (x1 > w)
		x1 = w;
	if (y1 > h)
		y1 = h;
	if (x1 <= x0 || y1 <= y0)
	{
		r->w = r->h = 0;
		return 0;
	}
	r->x = (Sint16)x0;
	r->y = (Sint16)y0;
	r->w = (Uint16)(x1 - x0);
	r->h = (Uint16)(y1 - y0);
	return 1;
}

int SDL_FillRect(SDL_Surface *dst, SDL_Rect *dstrect, Uint32 color)
{
	SDL_Rect r = dst->clip_rect;
	int x, y;

	if (dstrect)
	{
		SDL_Rect c = dst->clip_rect;
		int x0 = dstrect->x > c.x ? dstrect->x : c.x;
		int y0 = dstrect->y > c.y ? dstrect->y : c.y;
		int x1 = dstrect->x + dstrect->w < c.x + c.w ? dstrect->x + dstrect->w
													 : c.x + c.w;
		int y1 = dstrect->y + dstrect->h < c.y + c.h ? dstrect->y + dstrect->h
													 : c.y + c.h;

		r.x = (Sint16)x0;
		r.y = (Sint16)y0;
		r.w = (Uint16)(x1 > x0 ? x1 - x0 : 0);
		r.h = (Uint16)(y1 > y0 ? y1 - y0 : 0);
		*dstrect = r;
	}
	if (!r.w || !r.h)
		return 0;
	stale(dst);
	for (y = r.y; y < r.y + r.h; y++)
	{
		Uint8 *row = (Uint8 *)dst->pixels + y * dst->pitch;

		switch (dst->format->BytesPerPixel)
		{
		case 1:
			memset(row + r.x, (int)(color & 0xff), r.w);
			break;
		case 2:
		{
			Uint16 *p = (Uint16 *)row + r.x;

			for (x = 0; x < r.w; x++)
				p[x] = (Uint16)color;
			break;
		}
		default:
		{
			Uint32 *p = (Uint32 *)row + r.x;

			for (x = 0; x < r.w; x++)
				p[x] = color;
		}
		}
	}
	return 0;
}

/* --------------------------------------------------------------- blitting */

/* n bytes, in 64-bit words, eight at a time, when the two are aligned
   alike (musl's memcpy moves 32 bits at a time, half as fast into video
   memory) */
static void copy_bytes(void *to, const void *from, size_t n)
{
	Uint8 *d = to;
	const Uint8 *s = from;

	if (((uintptr_t)d ^ (uintptr_t)s) & 7)
	{
		memcpy(d, s, n);
		return;
	}
	while (n && ((uintptr_t)d & 7))
	{
		*d++ = *s++;
		n--;
	}
	{
		Uint64 *dw = (Uint64 *)(void *)d;
		const Uint64 *sw = (const Uint64 *)(const void *)s;

		for (; n >= 64; n -= 64, dw += 8, sw += 8)
		{
			Uint64 a = sw[0], b = sw[1], c = sw[2], e = sw[3], f = sw[4],
				   g = sw[5], h = sw[6], i = sw[7];

			dw[0] = a;
			dw[1] = b;
			dw[2] = c;
			dw[3] = e;
			dw[4] = f;
			dw[5] = g;
			dw[6] = h;
			dw[7] = i;
		}
		for (; n >= 8; n -= 8)
			*dw++ = *sw++;
		d = (Uint8 *)dw;
		s = (const Uint8 *)sw;
	}
	while (n--)
		*d++ = *s++;
}

static inline Uint16 to565(Uint8 r, Uint8 g, Uint8 b)
{
	return (Uint16)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3);
}

/* src over dst, a of 255 */
static inline Uint16 blend565(Uint32 src, Uint32 dst, unsigned a)
{
	/* the green in the top half, red and blue in the bottom, five bits of
	   alpha, each field room to multiply */
	Uint32 s = (src | src << 16) & 0x07e0f81f;
	Uint32 d = (dst | dst << 16) & 0x07e0f81f;

	a >>= 3;
	d = (d + ((s - d) * a >> 5)) & 0x07e0f81f;
	return (Uint16)(d | d >> 16);
}

/* The same for 32-bit pixels of 8-bit fields */
static inline Uint32 blend8888(Uint32 src, Uint32 dst, unsigned a)
{
	Uint32 srb = src & 0x00ff00ff, sg = src & 0x0000ff00;
	Uint32 drb = dst & 0x00ff00ff, dg = dst & 0x0000ff00;

	drb = (drb + ((srb - drb) * a >> 8)) & 0x00ff00ff;
	dg = (dg + ((sg - dg) * a >> 8)) & 0x0000ff00;
	return (dst & 0xff000000) | drb | dg;
}

/* The surface's RGB565 pixels, alpha and runs, made if stale */
static struct private_hwdata *alpha565(SDL_Surface *s)
{
	struct private_hwdata *h = s->hwdata;
	size_t pixels = (size_t)s->w * s->h;
	int x, y, n = 0;

	if (h && !h->stale)
		return h;
	if (!h)
	{
		h = calloc(1, sizeof(*h));
		if (!h)
			return NULL;
		/* a run at most each pixel */
		h->rgb = malloc(pixels * 2 + 2);
		h->alpha = malloc(pixels + 1);
		h->runs = malloc((pixels + 1) * sizeof(*h->runs));
		h->first = malloc(((size_t)s->h + 1) * sizeof(*h->first));
		if (!h->rgb || !h->alpha || !h->runs || !h->first)
		{
			free(h->rgb);
			free(h->alpha);
			free(h->runs);
			free(h->first);
			free(h);
			return NULL;
		}
		s->hwdata = h;
	}
	for (y = 0; y < s->h; y++)
	{
		h->first[y] = n;
		for (x = 0; x < s->w; x++)
		{
			Uint8 r, g, b, a;

			SDL_GetRGBA(get_pixel(s, x, y), s->format, &r, &g, &b, &a);
			h->rgb[y * s->w + x] = to565(r, g, b);
			h->alpha[y * s->w + x] = a;
			if (!a)
				continue;
			if (n > h->first[y] &&
				h->runs[n - 1].x + h->runs[n - 1].n == x &&
				h->runs[n - 1].opaque == (a == 255))
				h->runs[n - 1].n++;
			else
			{
				h->runs[n].x = (Uint16)x;
				h->runs[n].n = 1;
				h->runs[n].opaque = a == 255;
				n++;
			}
		}
	}
	h->first[s->h] = n;
	h->stale = 0;
	return h;
}

/* Per-pixel alpha onto RGB565, by the rows' runs */
static void blit_alpha565(SDL_Surface *src, const SDL_Rect *sr,
						  SDL_Surface *dst, const SDL_Rect *dr)
{
	struct private_hwdata *h = alpha565(src);
	int x0 = sr->x, x1 = sr->x + sr->w, y, i, x;

	if (!h)
		return;
	for (y = 0; y < sr->h; y++)
	{
		int row = sr->y + y;
		const Uint16 *s = h->rgb + row * src->w;
		const Uint8 *a = h->alpha + row * src->w;
		/* the destination's pixel for the source's x */
		Uint16 *d = (Uint16 *)((Uint8 *)dst->pixels +
							   (dr->y + y) * dst->pitch) +
					dr->x - x0;
		int lo = h->first[row], hi = h->first[row + 1];

		/* the first run that ends past x0: a font's row has every
		   character's, and a character is a few of them */
		while (lo < hi)
		{
			int mid = (lo + hi) / 2;

			if (h->runs[mid].x + h->runs[mid].n <= x0)
				lo = mid + 1;
			else
				hi = mid;
		}
		for (i = lo; i < h->first[row + 1]; i++)
		{
			const struct run *r = &h->runs[i];
			int from = r->x > x0 ? r->x : x0;
			int to = r->x + r->n < x1 ? r->x + r->n : x1;

			if (r->x >= x1)
				break;
			if (r->opaque)
			{
				if (to - from >= 16)
					copy_bytes(d + from, s + from, (size_t)(to - from) * 2);
				else
					for (x = from; x < to; x++)
						d[x] = s[x];
			}
			else
				for (x = from; x < to; x++)
					d[x] = blend565(s[x], d[x], a[x]);
		}
	}
}

/* Same format, 16 or 32 bits: copied, its colour key skipped, blended by
   the per-surface alpha (255 opaque) */
static void blit_same(SDL_Surface *src, const SDL_Rect *sr, SDL_Surface *dst,
					  const SDL_Rect *dr, int keyed, Uint32 key,
					  unsigned alpha)
{
	int bpp = src->format->BytesPerPixel, x, y;
	int rgb8888 = src->format->Rmask == 0x00ff0000 &&
				  src->format->Gmask == 0x0000ff00 &&
				  src->format->Bmask == 0x000000ff;

	for (y = 0; y < sr->h; y++)
	{
		const Uint8 *s = (const Uint8 *)src->pixels +
						 (sr->y + y) * src->pitch + sr->x * bpp;
		Uint8 *d = (Uint8 *)dst->pixels + (dr->y + y) * dst->pitch +
				   dr->x * bpp;

		if (!keyed && alpha == 255)
		{
			if (src == dst)
				memmove(d, s, (size_t)sr->w * bpp);
			else
				copy_bytes(d, s, (size_t)sr->w * bpp);
		}
		else if (bpp == 2)
		{
			const Uint16 *s16 = (const Uint16 *)s;
			Uint16 *d16 = (Uint16 *)d;

			for (x = 0; x < sr->w; x++)
				if (!keyed || s16[x] != key)
					d16[x] = alpha == 255 ? s16[x]
										  : blend565(s16[x], d16[x], alpha);
		}
		else
		{
			const Uint32 *s32 = (const Uint32 *)s;
			Uint32 *d32 = (Uint32 *)d;
			Uint32 rgb = src->format->Rmask | src->format->Gmask |
						 src->format->Bmask;

			for (x = 0; x < sr->w; x++)
			{
				if (keyed && (s32[x] & rgb) == (key & rgb))
					continue;
				if (alpha == 255)
					d32[x] = s32[x];
				else if (rgb8888)
					d32[x] = blend8888(s32[x], d32[x], alpha);
				else
				{
					Uint8 r, g, b, a, dr_, dg, db, da;

					SDL_GetRGBA(s32[x], src->format, &r, &g, &b, &a);
					SDL_GetRGBA(d32[x], dst->format, &dr_, &dg, &db, &da);
					d32[x] = SDL_MapRGBA(
						dst->format, (Uint8)(dr_ + ((r - dr_) * (int)alpha) / 255),
						(Uint8)(dg + ((g - dg) * (int)alpha) / 255),
						(Uint8)(db + ((b - db) * (int)alpha) / 255), da);
				}
			}
		}
	}
}

/* 8 bits onto any: through the source palette's colours in the
   destination's format (or, onto 8 bits, the nearest of its palette) */
static void blit_8(SDL_Surface *src, const SDL_Rect *sr, SDL_Surface *dst,
				   const SDL_Rect *dr, int keyed, Uint8 key, unsigned alpha)
{
	const SDL_Palette *p = src->format->palette;
	int dbpp = dst->format->BytesPerPixel, x, y, i;
	int identical = dbpp == 1 && same_palette(p, dst->format->palette);
	int colours = p->ncolors < 256 ? p->ncolors : 256;
	Uint32 map[256];

	/* the palette's colours; past them, as SDL 1.2 has them, black's */
	for (i = 0; i < colours; i++)
		map[i] = identical ? (Uint32)i
						   : SDL_MapRGB(dst->format, p->colors[i].r,
										p->colors[i].g, p->colors[i].b);
	for (; i < 256; i++)
		map[i] = identical ? (Uint32)i : SDL_MapRGB(dst->format, 0, 0, 0);
	for (y = 0; y < sr->h; y++)
	{
		const Uint8 *s = (const Uint8 *)src->pixels +
						 (sr->y + y) * src->pitch + sr->x;
		Uint8 *d = (Uint8 *)dst->pixels + (dr->y + y) * dst->pitch +
				   dr->x * dbpp;

		if (identical && !keyed)
		{
			memmove(d, s, sr->w);
			continue;
		}
		/* opaque: a loop each, none deciding per pixel (a game's whole
		   screen of tiles each frame) */
		if (alpha == 255 || dbpp == 1)
		{
			int w = sr->w;

			if (dbpp == 4)
			{
				Uint32 *d32 = (Uint32 *)d;

				if (!keyed)
				{
					for (x = 0; x + 4 <= w; x += 4)
					{
						Uint32 a = map[s[x]], b = map[s[x + 1]],
							   c = map[s[x + 2]], e = map[s[x + 3]];

						d32[x] = a;
						d32[x + 1] = b;
						d32[x + 2] = c;
						d32[x + 3] = e;
					}
					for (; x < w; x++)
						d32[x] = map[s[x]];
				}
				else
					for (x = 0; x < w; x++)
						if (s[x] != key)
							d32[x] = map[s[x]];
			}
			else if (dbpp == 2)
			{
				Uint16 *d16 = (Uint16 *)d;

				if (!keyed)
					for (x = 0; x < w; x++)
						d16[x] = (Uint16)map[s[x]];
				else
					for (x = 0; x < w; x++)
						if (s[x] != key)
							d16[x] = (Uint16)map[s[x]];
			}
			else if (!keyed)
				for (x = 0; x < w; x++)
					d[x] = (Uint8)map[s[x]];
			else
				for (x = 0; x < w; x++)
					if (s[x] != key)
						d[x] = (Uint8)map[s[x]];
			continue;
		}
		for (x = 0; x < sr->w; x++)
		{
			Uint32 pixel;

			if (keyed && s[x] == key)
				continue;
			pixel = map[s[x]];
			if (alpha != 255 && dbpp != 1)
			{
				if (dbpp == 2)
					pixel = blend565(pixel, ((Uint16 *)d)[x], alpha);
				else
					pixel = blend8888(pixel, ((Uint32 *)d)[x], alpha);
			}
			switch (dbpp)
			{
			case 1:
				d[x] = (Uint8)pixel;
				break;
			case 2:
				((Uint16 *)d)[x] = (Uint16)pixel;
				break;
			default:
				((Uint32 *)d)[x] = pixel;
			}
		}
	}
}

/* Any other: pixel by pixel, as SDL_SetAlpha's table has it */
static void blit_any(SDL_Surface *src, const SDL_Rect *sr, SDL_Surface *dst,
					 const SDL_Rect *dr)
{
	const SDL_PixelFormat *sf = src->format, *df = dst->format;
	int srcalpha = (src->flags & SDL_SRCALPHA) != 0;
	int keyed = (src->flags & SDL_SRCCOLORKEY) != 0;
	Uint32 rgb = sf->palette ? 0xff : sf->Rmask | sf->Gmask | sf->Bmask;
	/* copied, the pixels' last seen, by a hash of them: onto a palette, the
	   nearest colour's a search */
	Uint32 seen[64], seen_out[64];
	Uint8 have[64] = {0};
	int x, y;

	/* a source alpha channel blended ignores the colour key */
	if (srcalpha && sf->Amask)
		keyed = 0;
	for (y = 0; y < sr->h; y++)
		for (x = 0; x < sr->w; x++)
		{
			Uint32 sp = get_pixel(src, sr->x + x, sr->y + y);
			Uint8 r, g, b, a, dr_, dg, db, da;
			unsigned al;

			if (keyed && (sp & rgb) == (sf->colorkey & rgb))
				continue;
			if (!srcalpha)
			{
				unsigned h = (sp ^ sp >> 6 ^ sp >> 12 ^ sp >> 18 ^ sp >> 24) & 63;

				if (!have[h] || seen[h] != sp)
				{
					SDL_GetRGBA(sp, sf, &r, &g, &b, &a);
					/* copied: RGBA to RGBA whole, RGB to RGBA at the
					   per-surface alpha */
					if (!sf->Amask)
						a = sf->alpha;
					seen[h] = sp;
					seen_out[h] = SDL_MapRGBA(df, r, g, b, a);
					have[h] = 1;
				}
				put_pixel(dst, dr->x + x, dr->y + y, seen_out[h]);
				continue;
			}
			SDL_GetRGBA(sp, sf, &r, &g, &b, &a);
			al = sf->Amask ? a : sf->alpha;
			SDL_GetRGBA(get_pixel(dst, dr->x + x, dr->y + y), df, &dr_, &dg,
						&db, &da);
			dr_ = (Uint8)(dr_ + (((int)r - dr_) * (int)al) / 255);
			dg = (Uint8)(dg + (((int)g - dg) * (int)al) / 255);
			db = (Uint8)(db + (((int)b - db) * (int)al) / 255);
			/* RGBA onto RGBA leaves the destination's alpha; RGB onto RGBA
			   makes it opaque */
			if (!sf->Amask)
				da = SDL_ALPHA_OPAQUE;
			put_pixel(dst, dr->x + x, dr->y + y,
					  SDL_MapRGBA(df, dr_, dg, db, da));
		}
}

/* Both rectangles clipped already */
int SDL_LowerBlit(SDL_Surface *src, SDL_Rect *srcrect, SDL_Surface *dst,
				  SDL_Rect *dstrect)
{
	const SDL_Rect *sr = srcrect, *dr = dstrect;
	int srcalpha = (src->flags & SDL_SRCALPHA) != 0;
	int keyed = (src->flags & SDL_SRCCOLORKEY) != 0;
	const SDL_PixelFormat *sf = src->format, *df = dst->format;

	stale(dst);
	if (sf->palette)
	{
		blit_8(src, sr, dst, dr, keyed, (Uint8)sf->colorkey,
			   srcalpha ? sf->alpha : 255);
		return 0;
	}
	if (is_rgb565(df) && srcalpha && sf->Amask && sf->BytesPerPixel == 4)
	{
		blit_alpha565(src, sr, dst, dr);
		return 0;
	}
	if (!sf->Amask && !df->Amask && same_masks(sf, df))
	{
		blit_same(src, sr, dst, dr, keyed, sf->colorkey,
				  srcalpha ? sf->alpha : 255);
		return 0;
	}
	if (sf->Amask == df->Amask && same_masks(sf, df) && !srcalpha)
	{
		blit_same(src, sr, dst, dr, keyed, sf->colorkey, 255);
		return 0;
	}
	blit_any(src, sr, dst, dr);
	return 0;
}

int SDL_UpperBlit(SDL_Surface *src, SDL_Rect *srcrect, SDL_Surface *dst,
				  SDL_Rect *dstrect)
{
	SDL_Rect sr, dr;
	int dx, dy;

	if (!src || !dst)
	{
		SDL_SetError("SDL_UpperBlit: passed a NULL surface");
		return -1;
	}
	if (srcrect)
		sr = *srcrect;
	else
	{
		sr.x = sr.y = 0;
		sr.w = (Uint16)src->w;
		sr.h = (Uint16)src->h;
	}
	dr.x = dstrect ? dstrect->x : 0;
	dr.y = dstrect ? dstrect->y : 0;
	/* the source inside its surface, the destination moved with it */
	dx = dr.x - sr.x;
	dy = dr.y - sr.y;
	if (!clip(&sr, src->w, src->h))
		goto none;
	dr.x = (Sint16)(sr.x + dx);
	dr.y = (Sint16)(sr.y + dy);
	dr.w = sr.w;
	dr.h = sr.h;
	/* then inside the destination's clip rectangle, the source with it */
	{
		SDL_Rect c = dst->clip_rect;
		int x0 = dr.x > c.x ? dr.x : c.x;
		int y0 = dr.y > c.y ? dr.y : c.y;
		int x1 = dr.x + dr.w < c.x + c.w ? dr.x + dr.w : c.x + c.w;
		int y1 = dr.y + dr.h < c.y + c.h ? dr.y + dr.h : c.y + c.h;

		if (x1 <= x0 || y1 <= y0)
			goto none;
		sr.x = (Sint16)(sr.x + x0 - dr.x);
		sr.y = (Sint16)(sr.y + y0 - dr.y);
		dr.x = (Sint16)x0;
		dr.y = (Sint16)y0;
		dr.w = sr.w = (Uint16)(x1 - x0);
		dr.h = sr.h = (Uint16)(y1 - y0);
	}
	if (dstrect)
		*dstrect = dr;
	return SDL_LowerBlit(src, &sr, dst, &dr);
none:
	if (dstrect)
		dstrect->w = dstrect->h = 0;
	return 0;
}

int SDL_SoftStretch(SDL_Surface *src, SDL_Rect *srcrect, SDL_Surface *dst,
					SDL_Rect *dstrect)
{
	SDL_Rect sr = {0, 0, (Uint16)src->w, (Uint16)src->h};
	SDL_Rect dr = {0, 0, (Uint16)dst->w, (Uint16)dst->h};
	int bpp = src->format->BytesPerPixel;
	Uint8 *from = src->pixels;
	int pitch = src->pitch;
	int x, y;

	if (bpp != dst->format->BytesPerPixel)
	{
		SDL_SetError("Only works with same format surfaces");
		return -1;
	}
	if (srcrect)
		sr = *srcrect;
	if (dstrect)
		dr = *dstrect;
	if (sr.x < 0 || sr.y < 0 || sr.x + sr.w > src->w ||
		sr.y + sr.h > src->h || dr.x < 0 || dr.y < 0 ||
		dr.x + dr.w > dst->w || dr.y + dr.h > dst->h)
	{
		SDL_SetError("Invalid blit rectangle");
		return -1;
	}
	if (!sr.w || !sr.h || !dr.w || !dr.h)
		return 0;
	stale(dst);
	/* stretched onto itself: from a copy */
	if (src == dst)
	{
		from = malloc((size_t)pitch * src->h);
		if (!from)
			return -1;
		memcpy(from, src->pixels, (size_t)pitch * src->h);
	}
	for (y = 0; y < dr.h; y++)
	{
		const Uint8 *s = from + (sr.y + y * sr.h / dr.h) * pitch + sr.x * bpp;
		Uint8 *d = (Uint8 *)dst->pixels + (dr.y + y) * dst->pitch +
				   dr.x * bpp;

		if (sr.w == dr.w)
			memmove(d, s, (size_t)dr.w * bpp);
		else
			for (x = 0; x < dr.w; x++)
				memcpy(d + x * bpp, s + (x * sr.w / dr.w) * bpp, bpp);
	}
	if (from != src->pixels)
		free(from);
	return 0;
}

/* SDL 1.2's SDL_ConvertSurface: into a new surface of the format (its
   palette too), copied without the colour key or blending, then those
   kept */
SDL_Surface *SDL_ConvertSurface(SDL_Surface *src, SDL_PixelFormat *fmt,
								Uint32 flags)
{
	SDL_Surface *c = SDL_CreateRGBSurface(flags, src->w, src->h,
										  fmt->BitsPerPixel, fmt->Rmask,
										  fmt->Gmask, fmt->Bmask, fmt->Amask);
	Uint32 sflags = src->flags;
	SDL_Rect r = {0, 0, (Uint16)src->w, (Uint16)src->h};

	if (!c)
		return NULL;
	if (fmt->palette && c->format->palette)
	{
		int n = fmt->palette->ncolors < 256 ? fmt->palette->ncolors : 256;

		memcpy(c->format->palette->colors, fmt->palette->colors,
			   (size_t)n * sizeof(SDL_Color));
		c->format->palette->ncolors = n;
	}
	src->flags &= ~(SDL_SRCCOLORKEY | SDL_SRCALPHA);
	c->flags &= ~SDL_SRCALPHA;
	SDL_LowerBlit(src, &r, c, &r);
	src->flags = sflags;
	if (sflags & SDL_SRCCOLORKEY)
	{
		Uint8 cr, cg, cb, ca;

		if (src->format->palette && c->format->palette)
			SDL_SetColorKey(c, SDL_SRCCOLORKEY | (flags & SDL_RLEACCELOK),
							src->format->colorkey);
		else
		{
			SDL_GetRGBA(src->format->colorkey, src->format, &cr, &cg, &cb, &ca);
			SDL_SetColorKey(c, SDL_SRCCOLORKEY | (flags & SDL_RLEACCELOK),
							SDL_MapRGB(c->format, cr, cg, cb));
		}
	}
	if (sflags & SDL_SRCALPHA)
		SDL_SetAlpha(c, SDL_SRCALPHA, src->format->alpha);
	else if (c->format->Amask)
		c->flags |= SDL_SRCALPHA;
	return c;
}

SDL_Surface *SDL_DisplayFormat(SDL_Surface *surface)
{
	if (!s_screen)
	{
		SDL_SetError("No video mode has been set");
		return NULL;
	}
	return SDL_ConvertSurface(surface, s_screen->format,
							  surface->flags &
								  (SDL_SRCCOLORKEY | SDL_SRCALPHA |
								   SDL_RLEACCELOK));
}

SDL_Surface *SDL_DisplayFormatAlpha(SDL_Surface *surface)
{
	SDL_Surface *c =
		SDL_CreateRGBSurface(SDL_SRCALPHA, surface->w, surface->h, 32,
							 0x00ff0000, 0x0000ff00, 0x000000ff, 0xff000000);
	int keyed = (surface->flags & SDL_SRCCOLORKEY) != 0;
	const SDL_PixelFormat *f = surface->format;
	Uint32 rgb = f->palette ? 0xff : f->Rmask | f->Gmask | f->Bmask;
	int x, y;

	if (!c)
		return NULL;
	/* the alpha channel copied, or the colour key's pixels clear */
	for (y = 0; y < surface->h; y++)
		for (x = 0; x < surface->w; x++)
		{
			Uint32 p = get_pixel(surface, x, y);
			Uint8 r, g, b, a;

			SDL_GetRGBA(p, f, &r, &g, &b, &a);
			if (keyed && (p & rgb) == (f->colorkey & rgb))
				a = SDL_ALPHA_TRANSPARENT;
			put_pixel(c, x, y, SDL_MapRGBA(c->format, r, g, b, a));
		}
	return c;
}

/* ----------------------------------------------------------------- screen */

static int s_open, s_fb_width, s_fb_height, s_fb_bpp;

static void show_palette(void)
{
	SDL_Palette *p = s_screen->format->palette;
	Uint8 rgb[256 * 3];
	int i;

	if (!s_open || !p)
		return;
	for (i = 0; i < p->ncolors && i < 256; i++)
	{
		rgb[i * 3] = p->colors[i].r;
		rgb[i * 3 + 1] = p->colors[i].g;
		rgb[i * 3 + 2] = p->colors[i].b;
	}
	SM_FbSetColors(0, i, rgb);
}

SDL_Surface *SDL_SetVideoMode(int width, int height, int bpp, Uint32 flags)
{
	int fb_width = width <= 320 ? 320 : 640;

	if (bpp == 0)
		bpp = 16;
	if (bpp != 8 && bpp != 16 && bpp != 32)
	{
		SDL_SetError("only 8, 16 and 32 bits, not %d", bpp);
		return NULL;
	}
	if (width <= 0 || width > 640 || height <= 0 || height > 480)
	{
		SDL_SetError("only up to 640x480, not %dx%d", width, height);
		return NULL;
	}
	if (!s_open && SM_ConsoleOpen() < 0)
	{
		SDL_SetError("no console");
		return NULL;
	}
	s_open = 1;
	if (fb_width != s_fb_width || height != s_fb_height || bpp != s_fb_bpp)
	{
		if (SM_FbSetMode(fb_width, height, bpp) < 0)
		{
			SDL_SetError("no %dx%d mode in %d bits", fb_width, height, bpp);
			return NULL;
		}
		s_fb_width = fb_width;
		s_fb_height = height;
		s_fb_bpp = bpp;
	}
	if (s_screen && (s_screen->w != width || s_screen->h != height ||
					 s_screen->format->BitsPerPixel != bpp))
	{
		SDL_Surface *old = s_screen;

		s_screen = NULL;
		SDL_FreeSurface(old);
	}
	if (!s_screen)
	{
		s_screen = bpp == 32
					   ? SDL_CreateRGBSurface(0, width, height, 32, 0x00ff0000,
											  0x0000ff00, 0x000000ff, 0)
					   : SDL_CreateRGBSurface(0, width, height, bpp, 0, 0, 0, 0);
		if (!s_screen)
			return NULL;
	}
	s_screen->flags = SDL_SWSURFACE |
					  (flags & (SDL_FULLSCREEN | SDL_HWPALETTE));
	s_inited |= SDL_INIT_VIDEO;
	return s_screen;
}

SDL_Surface *SDL_GetVideoSurface(void)
{
	return s_screen;
}

static void present(void)
{
	int pitch, y, bytes;
	Uint8 *page;

	if (!s_screen || !(page = SM_FbBackPage(&pitch)))
		return;
	bytes = s_screen->w * s_screen->format->BytesPerPixel;
	for (y = 0; y < s_screen->h; y++)
		copy_bytes(page + y * pitch,
				   (Uint8 *)s_screen->pixels + y * s_screen->pitch, bytes);
	SM_FbFlip();
}

int SDL_Flip(SDL_Surface *screen)
{
	(void)screen;
	present();
	return 0;
}

/* The whole screen each time: the page not shown has an older frame */
void SDL_UpdateRects(SDL_Surface *screen, int numrects, SDL_Rect *rects)
{
	(void)screen;
	(void)numrects;
	(void)rects;
	present();
}

void SDL_UpdateRect(SDL_Surface *screen, Sint32 x, Sint32 y, Uint32 w,
					Uint32 h)
{
	(void)screen;
	(void)x;
	(void)y;
	(void)w;
	(void)h;
	present();
}

void SDL_WM_SetCaption(const char *title, const char *icon)
{
	(void)title;
	(void)icon;
}

void SDL_WM_SetIcon(SDL_Surface *icon, Uint8 *mask)
{
	(void)icon;
	(void)mask;
}

/* The game draws its own pointer, or has none */
int SDL_ShowCursor(int toggle)
{
	(void)toggle;
	return SDL_DISABLE;
}

/* ----------------------------------------------------------------- events */

#define QUEUE 256

static SDL_Event s_queue[QUEUE];
static int s_head, s_len;
static Uint8 s_keystate[SDLK_LAST];
static int s_unicode, s_repeat;

/* The core's scancodes for the keys that type no character, as SDL 1.2's
   keys, with their names */
static const struct
{
	SDL_Scancode sc;
	SDLKey sym;
	const char *name;
} s_keys[] = {
	{SDL_SCANCODE_CAPSLOCK, SDLK_CAPSLOCK, "caps lock"},
	{SDL_SCANCODE_F1, SDLK_F1, "f1"},
	{SDL_SCANCODE_F2, SDLK_F2, "f2"},
	{SDL_SCANCODE_F3, SDLK_F3, "f3"},
	{SDL_SCANCODE_F4, SDLK_F4, "f4"},
	{SDL_SCANCODE_F5, SDLK_F5, "f5"},
	{SDL_SCANCODE_F6, SDLK_F6, "f6"},
	{SDL_SCANCODE_F7, SDLK_F7, "f7"},
	{SDL_SCANCODE_F8, SDLK_F8, "f8"},
	{SDL_SCANCODE_F9, SDLK_F9, "f9"},
	{SDL_SCANCODE_F10, SDLK_F10, "f10"},
	{SDL_SCANCODE_F11, SDLK_F11, "f11"},
	{SDL_SCANCODE_F12, SDLK_F12, "f12"},
	{SDL_SCANCODE_PRINTSCREEN, SDLK_PRINT, "print screen"},
	{SDL_SCANCODE_SCROLLLOCK, SDLK_SCROLLOCK, "scroll lock"},
	{SDL_SCANCODE_PAUSE, SDLK_PAUSE, "pause"},
	{SDL_SCANCODE_INSERT, SDLK_INSERT, "insert"},
	{SDL_SCANCODE_HOME, SDLK_HOME, "home"},
	{SDL_SCANCODE_PAGEUP, SDLK_PAGEUP, "page up"},
	{SDL_SCANCODE_END, SDLK_END, "end"},
	{SDL_SCANCODE_PAGEDOWN, SDLK_PAGEDOWN, "page down"},
	{SDL_SCANCODE_RIGHT, SDLK_RIGHT, "right"},
	{SDL_SCANCODE_LEFT, SDLK_LEFT, "left"},
	{SDL_SCANCODE_DOWN, SDLK_DOWN, "down"},
	{SDL_SCANCODE_UP, SDLK_UP, "up"},
	{SDL_SCANCODE_NUMLOCKCLEAR, SDLK_NUMLOCK, "numlock"},
	{SDL_SCANCODE_KP_DIVIDE, SDLK_KP_DIVIDE, "[/]"},
	{SDL_SCANCODE_KP_MULTIPLY, SDLK_KP_MULTIPLY, "[*]"},
	{SDL_SCANCODE_KP_MINUS, SDLK_KP_MINUS, "[-]"},
	{SDL_SCANCODE_KP_PLUS, SDLK_KP_PLUS, "[+]"},
	{SDL_SCANCODE_KP_ENTER, SDLK_KP_ENTER, "enter"},
	{SDL_SCANCODE_KP_1, SDLK_KP1, "[1]"},
	{SDL_SCANCODE_KP_2, SDLK_KP2, "[2]"},
	{SDL_SCANCODE_KP_3, SDLK_KP3, "[3]"},
	{SDL_SCANCODE_KP_4, SDLK_KP4, "[4]"},
	{SDL_SCANCODE_KP_5, SDLK_KP5, "[5]"},
	{SDL_SCANCODE_KP_6, SDLK_KP6, "[6]"},
	{SDL_SCANCODE_KP_7, SDLK_KP7, "[7]"},
	{SDL_SCANCODE_KP_8, SDLK_KP8, "[8]"},
	{SDL_SCANCODE_KP_9, SDLK_KP9, "[9]"},
	{SDL_SCANCODE_KP_0, SDLK_KP0, "[0]"},
	{SDL_SCANCODE_KP_PERIOD, SDLK_KP_PERIOD, "[.]"},
	{SDL_SCANCODE_KP_EQUALS, SDLK_KP_EQUALS, "equals"},
	{SDL_SCANCODE_APPLICATION, SDLK_MENU, "menu"},
	{SDL_SCANCODE_LCTRL, SDLK_LCTRL, "left ctrl"},
	{SDL_SCANCODE_LSHIFT, SDLK_LSHIFT, "left shift"},
	{SDL_SCANCODE_LALT, SDLK_LALT, "left alt"},
	{SDL_SCANCODE_LGUI, SDLK_LSUPER, "left super"},
	{SDL_SCANCODE_RCTRL, SDLK_RCTRL, "right ctrl"},
	{SDL_SCANCODE_RSHIFT, SDLK_RSHIFT, "right shift"},
	{SDL_SCANCODE_RALT, SDLK_RALT, "right alt"},
	{SDL_SCANCODE_RGUI, SDLK_RSUPER, "right super"},
};

/* The ASCII keys' names, as SDL 1.2 has them */
static const char *const s_ascii_names[128] = {
	['\b'] = "backspace", ['\t'] = "tab",	 ['\r'] = "return",
	[27] = "escape",	  [' '] = "space",	 [127] = "delete",
};

static SDLKey sdl12_key(SDL_Scancode sc, uint32_t keycode)
{
	size_t i;

	/* SDL 1.2's keys for characters are SDL 2's: the ASCII code */
	if (keycode < 128)
		return (SDLKey)keycode;
	for (i = 0; i < sizeof(s_keys) / sizeof(s_keys[0]); i++)
		if (s_keys[i].sc == sc)
			return s_keys[i].sym;
	return SDLK_UNKNOWN;
}

char *SDL_GetKeyName(SDLKey key)
{
	static char one[2];
	size_t i;

	if (key < 128)
	{
		if (s_ascii_names[key])
			return (char *)s_ascii_names[key];
		if (key > ' ' && key < 127)
		{
			one[0] = (char)key;
			one[1] = '\0';
			return one;
		}
	}
	for (i = 0; i < sizeof(s_keys) / sizeof(s_keys[0]); i++)
		if (s_keys[i].sym == key)
			return (char *)s_keys[i].name;
	return (char *)"unknown key";
}

static void push(const SDL_Event *e)
{
	if (s_len == QUEUE)
		return;
	s_queue[(s_head + s_len) % QUEUE] = *e;
	s_len++;
}

/* SDL 1.2's characters with their keys: Return, Backspace, Tab, Escape and
   Delete's own, the rest the core's typed text */
static Uint16 control_char(SDLKey sym)
{
	switch (sym)
	{
	case SDLK_RETURN:
	case SDLK_BACKSPACE:
	case SDLK_TAB:
	case SDLK_ESCAPE:
	case SDLK_DELETE:
		return (Uint16)sym;
	case SDLK_KP_ENTER:
		return '\r';
	default:
		return 0;
	}
}

void smsdl_front_emit(const struct smsdl_event *c)
{
	SDL_Event e;
	SDLKey sym;

	switch (c->type)
	{
	case SMSDL_KEY:
		sym = sdl12_key(c->scancode, c->keycode);
		if (sym == SDLK_UNKNOWN)
			return;
		s_keystate[sym] = (Uint8)c->down;
		/* the console's repeats, only when asked for */
		if (c->repeat && !s_repeat)
			return;
		memset(&e, 0, sizeof(e));
		e.type = c->down ? SDL_KEYDOWN : SDL_KEYUP;
		e.key.state = c->down ? SDL_PRESSED : SDL_RELEASED;
		e.key.keysym.scancode = (Uint8)c->raw;
		e.key.keysym.sym = sym;
		/* SDL 2's modifier bits are SDL 1.2's */
		e.key.keysym.mod = (SDLMod)c->mod;
		if (c->down && s_unicode)
			e.key.keysym.unicode = control_char(sym);
		push(&e);
		break;
	case SMSDL_TEXT:
		/* onto the key just queued, as SDL 1.2 gives it */
		if (s_len)
		{
			SDL_Event *last = &s_queue[(s_head + s_len - 1) % QUEUE];

			if (last->type == SDL_KEYDOWN)
				last->key.keysym.unicode = (Uint8)c->text[0];
		}
		break;
	default:
		/* the mouse and the pads aren't SDL 1.2's here yet */
		break;
	}
}

void SDL_PumpEvents(void)
{
	smsdl_poll();
}

int SDL_PollEvent(SDL_Event *event)
{
	if (s_len == 0)
		SDL_PumpEvents();
	if (s_len == 0)
		return 0;
	if (event)
	{
		*event = s_queue[s_head];
		s_head = (s_head + 1) % QUEUE;
		s_len--;
	}
	return 1;
}

int SDL_WaitEvent(SDL_Event *event)
{
	while (!SDL_PollEvent(event))
		smsdl_wait(-1);
	return 1;
}

int SDL_EnableUNICODE(int enable)
{
	int was = s_unicode;

	if (enable >= 0)
	{
		s_unicode = enable;
		smsdl_text_input(enable);
	}
	return was;
}

int SDL_EnableKeyRepeat(int delay, int interval)
{
	(void)interval;
	s_repeat = delay != 0;
	return 0;
}

Uint8 *SDL_GetKeyState(int *numkeys)
{
	if (numkeys)
		*numkeys = SDLK_LAST;
	return s_keystate;
}

SDLMod SDL_GetModState(void)
{
	return (SDLMod)smsdl_mod_state();
}

void SDL_SetModState(SDLMod modstate)
{
	smsdl_set_mod_state((uint16_t)modstate);
}
