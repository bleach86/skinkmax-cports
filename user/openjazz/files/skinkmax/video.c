/*
 * OpenJazz on Skink Max: SDL 2's 8-bit surfaces (SDL_video.h), in
 * software, and the screen they're shown on.
 *
 *   surfaces : 8 bits through a palette, as SDL's; blits map between
 *              palettes as SDL 2's do, which the game recolours its fonts
 *              and sprites with
 *   screen   : the framebuffer's 8-bit mode, the game's 320x200, through
 *              libskinkmax; the game's palette the hardware's, changed
 *              with the picture it's for
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#include "SDL.h"
#include <libskinkmax.h>

/* --------------------------------------------------------------- palettes */

/* Each palette's colours, as they change, get a number no other palette's
 * have had, so that what's kept for them (a blit's map, the exact
 * colours' table) is never taken for another's */
static Uint32 palette_serial;

static Uint32 next_version(void)
{
	if (!++palette_serial)
		palette_serial = 1;
	return palette_serial;
}

static SDL_Palette *new_palette(void)
{
	SDL_Palette *p = calloc(1, sizeof(*p));

	if (!p || !(p->colors = malloc(256 * sizeof(SDL_Color))))
	{
		free(p);
		return NULL;
	}
	/* white, as SDL_AllocPalette's */
	memset(p->colors, 0xff, 256 * sizeof(SDL_Color));
	p->ncolors = 256;
	p->version = next_version();
	p->refcount = 1;
	return p;
}

int SDL_SetPaletteColors(SDL_Palette *palette, const SDL_Color *colors,
						 int firstcolor, int ncolors)
{
	if (!palette || firstcolor < 0 || firstcolor >= palette->ncolors)
		return SDL_SetError("palette colours out of range");
	if (ncolors > palette->ncolors - firstcolor)
		ncolors = palette->ncolors - firstcolor;
	if (ncolors <= 0)
		return 0;
	if (colors != palette->colors + firstcolor)
		memmove(palette->colors + firstcolor, colors,
				ncolors * sizeof(SDL_Color));
	palette->version = next_version();
	return 0;
}

/* SDL_FindColor's: the first of the nearest, alpha counted */
static Uint8 find_color(const SDL_Palette *pal, Uint8 r, Uint8 g, Uint8 b,
						Uint8 a)
{
	unsigned int smallest = ~0u;
	int i, pixel = 0;

	for (i = 0; i < pal->ncolors; i++)
	{
		int rd = pal->colors[i].r - r, gd = pal->colors[i].g - g;
		int bd = pal->colors[i].b - b, ad = pal->colors[i].a - a;
		unsigned int distance =
			(unsigned int)(rd * rd + gd * gd + bd * bd + ad * ad);

		if (distance < smallest)
		{
			pixel = i;
			if (!distance)
				break;
			smallest = distance;
		}
	}
	return (Uint8)pixel;
}

/* The first index of each of a palette's colours, for the colours found
 * exactly, as find_color would find them, without searching: a blit's map
 * is made again each time the game recolours a sprite (the player's, each
 * frame), its 256 colours each a search of 256 at 70 MHz. Kept for the
 * last palette asked about, the screen's. */
static struct
{
	Uint32 version;
	Uint32 rgba[512];
	Sint16 index[512]; /* -1: free */
} exact;

static Uint32 rgba(const SDL_Color *c)
{
	return (Uint32)c->r | (Uint32)c->g << 8 | (Uint32)c->b << 16 |
		   (Uint32)c->a << 24;
}

static unsigned int exact_slot(Uint32 key)
{
	return (key * 2654435761u) >> 23; /* 9 bits */
}

static void exact_make(const SDL_Palette *pal)
{
	int i;

	if (exact.version == pal->version)
		return;
	exact.version = pal->version;
	memset(exact.index, 0xff, sizeof(exact.index));
	for (i = 0; i < pal->ncolors; i++)
	{
		Uint32 key = rgba(&pal->colors[i]);
		unsigned int h = exact_slot(key);

		while (exact.index[h] >= 0 && exact.rgba[h] != key)
			h = (h + 1) & 511;
		/* the first index with the colour, as find_color stops at */
		if (exact.index[h] < 0)
		{
			exact.rgba[h] = key;
			exact.index[h] = (Sint16)i;
		}
	}
}

static Uint8 map_color(const SDL_Palette *pal, const SDL_Color *c)
{
	Uint32 key = rgba(c);
	unsigned int h = exact_slot(key);

	while (exact.index[h] >= 0)
	{
		if (exact.rgba[h] == key)
			return (Uint8)exact.index[h];
		h = (h + 1) & 511;
	}
	return find_color(pal, c->r, c->g, c->b, c->a);
}

Uint32 SDL_MapRGB(const SDL_PixelFormat *format, Uint8 r, Uint8 g, Uint8 b)
{
	return format && format->palette
			   ? find_color(format->palette, r, g, b, SDL_ALPHA_OPAQUE)
			   : 0;
}

/* --------------------------------------------------------------- surfaces */

/* A blit's map from one palette to another, as SDL 2's SDL_MapSurface
 * keeps it: made again when either palette's colours change */
struct SM_BlitMap
{
	const SDL_Palette *dst;
	Uint32 src_version, dst_version;
	int identity;
	Uint8 table[256];
};

SDL_Surface *SDL_CreateRGBSurfaceWithFormat(Uint32 flags, int width,
											int height, int depth,
											Uint32 format)
{
	SDL_Surface *s;
	SDL_PixelFormat *f;

	(void)flags;
	(void)depth;
	if (format != SDL_PIXELFORMAT_INDEX8 || width <= 0 || height <= 0)
	{
		SDL_SetError("only 8-bit surfaces");
		return NULL;
	}
	s = calloc(1, sizeof(*s));
	f = calloc(1, sizeof(*f));
	if (!s || !f)
		goto fail;
	s->format = f;
	f->format = format;
	f->BitsPerPixel = 8;
	f->BytesPerPixel = 1;
	if (!(f->palette = new_palette()))
		goto fail;
	s->w = width;
	s->h = height;
	/* rows of whole words, as SDL's; a word more at the end, which
	 * SM_FbPresent reads past the last row */
	s->pitch = (width + 3) & ~3;
	if (!(s->pixels = calloc(1, (size_t)s->pitch * height + 8)))
		goto fail;
	if (!(s->map = calloc(1, sizeof(*s->map))))
		goto fail;
	s->clip_rect.w = width;
	s->clip_rect.h = height;
	return s;

fail:
	SDL_FreeSurface(s);
	if (!s)
		free(f);
	SDL_SetError("out of memory");
	return NULL;
}

void SDL_FreeSurface(SDL_Surface *surface)
{
	if (!surface)
		return;
	if (surface->format)
	{
		if (surface->format->palette)
		{
			free(surface->format->palette->colors);
			free(surface->format->palette);
		}
		free(surface->format);
	}
	free(surface->map);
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

/* a within b, into out; false if nothing is left */
static int intersect(const SDL_Rect *a, const SDL_Rect *b, SDL_Rect *out)
{
	int x0 = a->x > b->x ? a->x : b->x;
	int y0 = a->y > b->y ? a->y : b->y;
	int x1 = a->x + a->w < b->x + b->w ? a->x + a->w : b->x + b->w;
	int y1 = a->y + a->h < b->y + b->h ? a->y + a->h : b->y + b->h;

	out->x = x0;
	out->y = y0;
	out->w = x1 > x0 ? x1 - x0 : 0;
	out->h = y1 > y0 ? y1 - y0 : 0;
	return out->w > 0 && out->h > 0;
}

SDL_bool SDL_SetClipRect(SDL_Surface *surface, const SDL_Rect *rect)
{
	SDL_Rect full;

	if (!surface)
		return SDL_FALSE;
	full.x = full.y = 0;
	full.w = surface->w;
	full.h = surface->h;
	if (!rect)
	{
		surface->clip_rect = full;
		return SDL_TRUE;
	}
	return intersect(rect, &full, &surface->clip_rect) ? SDL_TRUE : SDL_FALSE;
}

int SDL_FillRect(SDL_Surface *dst, const SDL_Rect *rect, Uint32 color)
{
	SDL_Rect r;
	int y;

	if (!dst)
		return SDL_SetError("no surface to fill");
	if (!rect)
		r = dst->clip_rect;
	else if (!intersect(rect, &dst->clip_rect, &r))
		return 0;
	for (y = 0; y < r.h; y++)
		memset((Uint8 *)dst->pixels + (size_t)(r.y + y) * dst->pitch + r.x,
			   (int)(color & 0xff), (size_t)r.w);
	return 0;
}

int SDL_FillRects(SDL_Surface *dst, const SDL_Rect *rects, int count,
				  Uint32 color)
{
	int i;

	if (!rects)
		return SDL_SetError("no rectangles to fill");
	for (i = 0; i < count; i++)
		SDL_FillRect(dst, &rects[i], color);
	return 0;
}

int SDL_SetColorKey(SDL_Surface *surface, int flag, Uint32 key)
{
	if (!surface)
		return SDL_SetError("no surface");
	surface->has_key = flag != 0;
	surface->key = key & 0xff;
	return 0;
}

int SDL_GetColorKey(SDL_Surface *surface, Uint32 *key)
{
	if (!surface || !surface->has_key)
		return SDL_SetError("no colour key");
	if (key)
		*key = surface->key;
	return 0;
}

/* The source's map onto the destination's palette, made again if either
 * changed since: SDL_MapSurface's Map1to1 */
static const struct SM_BlitMap *blit_map(SDL_Surface *src,
										 const SDL_Surface *dst)
{
	struct SM_BlitMap *m = src->map;
	const SDL_Palette *sp = src->format->palette, *dp = dst->format->palette;
	int i;

	if (m->dst == dp && m->src_version == sp->version &&
		m->dst_version == dp->version)
		return m;
	m->dst = dp;
	m->src_version = sp->version;
	m->dst_version = dp->version;
	m->identity = sp->ncolors <= dp->ncolors &&
				  !memcmp(sp->colors, dp->colors,
						  (size_t)sp->ncolors * sizeof(SDL_Color));
	if (!m->identity)
	{
		exact_make(dp);
		for (i = 0; i < sp->ncolors; i++)
			m->table[i] = map_color(dp, &sp->colors[i]);
	}
	return m;
}

int SDL_BlitSurface(SDL_Surface *src, const SDL_Rect *srcrect,
					SDL_Surface *dst, SDL_Rect *dstrect)
{
	SDL_Rect s, d, full, clipped;
	const struct SM_BlitMap *map;
	int x, y;

	if (!src || !dst)
		return SDL_SetError("no surface to blit");

	/* the source's part within it, then where it lands within the
	 * destination's clip */
	full.x = full.y = 0;
	full.w = src->w;
	full.h = src->h;
	if (srcrect)
	{
		if (!intersect(srcrect, &full, &s))
			goto none;
		d.x = (dstrect ? dstrect->x : 0) + s.x - srcrect->x;
		d.y = (dstrect ? dstrect->y : 0) + s.y - srcrect->y;
	}
	else
	{
		s = full;
		d.x = dstrect ? dstrect->x : 0;
		d.y = dstrect ? dstrect->y : 0;
	}
	d.w = s.w;
	d.h = s.h;
	if (!intersect(&d, &dst->clip_rect, &clipped))
		goto none;
	s.x += clipped.x - d.x;
	s.y += clipped.y - d.y;
	d = clipped;
	if (dstrect)
		*dstrect = d;

	map = blit_map(src, dst);
	for (y = 0; y < d.h; y++)
	{
		const Uint8 *from =
			(const Uint8 *)src->pixels + (size_t)(s.y + y) * src->pitch + s.x;
		Uint8 *to = (Uint8 *)dst->pixels + (size_t)(d.y + y) * dst->pitch + d.x;

		if (map->identity && !src->has_key)
			memcpy(to, from, (size_t)d.w);
		else if (map->identity)
		{
			Uint8 key = (Uint8)src->key;

			for (x = 0; x < d.w; x++)
				if (from[x] != key)
					to[x] = from[x];
		}
		else
		{
			for (x = 0; x < d.w; x++)
				if (!src->has_key || from[x] != (Uint8)src->key)
					to[x] = map->table[from[x]];
		}
	}
	return 0;

none:
	if (dstrect)
		dstrect->w = dstrect->h = 0;
	return 0;
}

/* ----------------------------------------------------------------- screen */

/* The hardware's palette as the game last set it, and whether it changed
 * since the last picture */
static Uint8 screen_rgb[256 * 3];
static int screen_first = 256, screen_last = -1;

int SM_ScreenOpen(int width, int height)
{
	if (SM_FbSetMode(width, height, 8) < 0)
		return SDL_SetError("no %dx%d 8-bit framebuffer", width, height);
	/* the pointer over the screen, two of the mouse's counts a pixel */
	SM_SDLMouseArea(width, height, 2);
	return 0;
}

void SM_ScreenColors(const SDL_Color *colors, int first, int n)
{
	int i;

	if (first < 0 || first > 255 || n <= 0)
		return;
	if (n > 256 - first)
		n = 256 - first;
	for (i = 0; i < n; i++)
	{
		screen_rgb[(first + i) * 3 + 0] = colors[i].r;
		screen_rgb[(first + i) * 3 + 1] = colors[i].g;
		screen_rgb[(first + i) * 3 + 2] = colors[i].b;
	}
	if (first < screen_first)
		screen_first = first;
	if (first + n - 1 > screen_last)
		screen_last = first + n - 1;
}

void SM_ScreenShow(const SDL_Surface *surface)
{
	SM_FbPresent((const uint8_t *)surface->pixels, surface->pitch);
	/* the picture's colours with it, as it lands */
	if (screen_last >= screen_first)
	{
		SM_FbSetColors(screen_first, screen_last - screen_first + 1,
					   screen_rgb + screen_first * 3);
		screen_first = 256;
		screen_last = -1;
	}
}
