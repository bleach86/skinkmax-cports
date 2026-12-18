/*
 * The Ur-Quan Masters on Skink Max: SDL 2's surfaces (SDL.h), in
 * software, as the game uses them:
 *
 *   formats : 8 bits through a palette, or 24 or 32 bits in masks a byte
 *             wide each
 *   blits   : SDL 2's, as its own C blitter (SDL_blit_slow.c) does them:
 *             the colour key compared without the alpha; the source's
 *             alpha times the surface's alpha mod; BLEND as
 *             dst = src * srcA + dst * (1 - srcA), and NONE copying the
 *             colour, and the alpha where the target has some
 *   convert : a copy in the new format, the colour key kept, or turned
 *             into alpha where the new format has alpha, as SDL 2's
 *             SDL_ConvertSurface does
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#include "SDL.h"

/* --------------------------------------------------------------- formats */

/* A mask's lowest bit; masks here are a byte wide, or none */
static Uint8 mask_shift(Uint32 mask)
{
	return mask ? (Uint8)__builtin_ctz(mask) : 0;
}

static int byte_wide(Uint32 mask)
{
	return !mask || (mask >> mask_shift(mask)) == 0xff;
}

static SDL_PixelFormat *new_format(int depth, Uint32 Rmask, Uint32 Gmask,
								   Uint32 Bmask, Uint32 Amask)
{
	SDL_PixelFormat *f;

	if (depth != 8 && depth != 24 && depth != 32)
	{
		SDL_SetError("only 8-, 24- and 32-bit surfaces, not %d", depth);
		return NULL;
	}
	if (depth != 8 && (!byte_wide(Rmask) || !byte_wide(Gmask) ||
					   !byte_wide(Bmask) || !byte_wide(Amask)))
	{
		SDL_SetError("only masks a byte wide");
		return NULL;
	}
	f = calloc(1, sizeof(*f));
	if (!f)
		return NULL;
	f->BitsPerPixel = (Uint8)depth;
	f->BytesPerPixel = (Uint8)(depth / 8);
	if (depth == 8)
	{
		int i;

		f->palette = calloc(1, sizeof(*f->palette));
		if (f->palette)
			f->palette->colors = malloc(256 * sizeof(SDL_Color));
		if (!f->palette || !f->palette->colors)
		{
			if (f->palette)
				free(f->palette);
			free(f);
			return NULL;
		}
		/* SDL 2's: a new palette is all white */
		f->palette->ncolors = 256;
		f->palette->refcount = 1;
		for (i = 0; i < 256; i++)
			f->palette->colors[i] = (SDL_Color){ 255, 255, 255, 255 };
		/* SDL's 8-bit formats: no masks, each channel 8 bits lost */
		f->Rloss = f->Gloss = f->Bloss = f->Aloss = 8;
		return f;
	}
	f->Rmask = Rmask;
	f->Gmask = Gmask;
	f->Bmask = Bmask;
	f->Amask = Amask;
	f->Rshift = mask_shift(Rmask);
	f->Gshift = mask_shift(Gmask);
	f->Bshift = mask_shift(Bmask);
	f->Ashift = mask_shift(Amask);
	f->Rloss = Rmask ? 0 : 8;
	f->Gloss = Gmask ? 0 : 8;
	f->Bloss = Bmask ? 0 : 8;
	f->Aloss = Amask ? 0 : 8;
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

/* -------------------------------------------------------------- surfaces */

SDL_Surface *SDL_CreateRGBSurface(Uint32 flags, int width, int height,
								  int depth, Uint32 Rmask, Uint32 Gmask,
								  Uint32 Bmask, Uint32 Amask)
{
	SDL_Surface *s;

	(void)flags;
	if (width < 0 || height < 0)
	{
		SDL_SetError("a %dx%d surface", width, height);
		return NULL;
	}
	s = calloc(1, sizeof(*s));
	if (!s)
	{
		SDL_SetError("out of memory");
		return NULL;
	}
	s->format = new_format(depth, Rmask, Gmask, Bmask, Amask);
	if (!s->format)
	{
		free(s);
		return NULL;
	}
	s->w = width;
	s->h = height;
	s->pitch = (width * s->format->BytesPerPixel + 3) & ~3;
	/* At least a byte, so a 0x0 surface (a format's holder) has pixels */
	s->pixels = calloc((size_t)s->pitch * (size_t)height + 1, 1);
	if (!s->pixels)
	{
		free_format(s->format);
		free(s);
		SDL_SetError("out of memory for a %dx%d surface", width, height);
		return NULL;
	}
	s->clip_rect = (SDL_Rect){ 0, 0, width, height };
	s->blend = Amask ? SDL_BLENDMODE_BLEND : SDL_BLENDMODE_NONE;
	s->alpha_mod = 255;
	return s;
}

void SDL_FreeSurface(SDL_Surface *surface)
{
	if (!surface)
		return;
	free_format(surface->format);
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

/* The part of a inside b, in a; false if none */
static int intersect(SDL_Rect *a, const SDL_Rect *b)
{
	int x0 = a->x > b->x ? a->x : b->x;
	int y0 = a->y > b->y ? a->y : b->y;
	int x1 = a->x + a->w < b->x + b->w ? a->x + a->w : b->x + b->w;
	int y1 = a->y + a->h < b->y + b->h ? a->y + a->h : b->y + b->h;

	a->x = x0;
	a->y = y0;
	a->w = x1 > x0 ? x1 - x0 : 0;
	a->h = y1 > y0 ? y1 - y0 : 0;
	return a->w > 0 && a->h > 0;
}

SDL_bool SDL_SetClipRect(SDL_Surface *surface, const SDL_Rect *rect)
{
	SDL_Rect whole = { 0, 0, surface->w, surface->h };

	if (!rect)
	{
		surface->clip_rect = whole;
		return SDL_TRUE;
	}
	surface->clip_rect = *rect;
	return intersect(&surface->clip_rect, &whole) ? SDL_TRUE : SDL_FALSE;
}

void SDL_GetClipRect(SDL_Surface *surface, SDL_Rect *rect)
{
	if (surface && rect)
		*rect = surface->clip_rect;
}

int SDL_SetColorKey(SDL_Surface *surface, int flag, Uint32 key)
{
	if (!surface)
		return SDL_SetError("no surface");
	surface->has_key = flag != 0;
	surface->key = key;
	return 0;
}

int SDL_GetColorKey(SDL_Surface *surface, Uint32 *key)
{
	if (!surface)
		return SDL_SetError("no surface");
	if (!surface->has_key)
		return SDL_SetError("no colour key");
	if (key)
		*key = surface->key;
	return 0;
}

int SDL_SetSurfaceAlphaMod(SDL_Surface *surface, Uint8 alpha)
{
	if (!surface)
		return SDL_SetError("no surface");
	surface->alpha_mod = alpha;
	return 0;
}

int SDL_GetSurfaceAlphaMod(SDL_Surface *surface, Uint8 *alpha)
{
	if (!surface)
		return SDL_SetError("no surface");
	if (alpha)
		*alpha = surface->alpha_mod;
	return 0;
}

int SDL_SetSurfaceBlendMode(SDL_Surface *surface, SDL_BlendMode blendMode)
{
	if (!surface)
		return SDL_SetError("no surface");
	if (blendMode != SDL_BLENDMODE_NONE && blendMode != SDL_BLENDMODE_BLEND)
		return SDL_SetError("only no blending, or blending by alpha");
	surface->blend = blendMode;
	return 0;
}

int SDL_GetSurfaceBlendMode(SDL_Surface *surface, SDL_BlendMode *blendMode)
{
	if (!surface)
		return SDL_SetError("no surface");
	if (blendMode)
		*blendMode = surface->blend;
	return 0;
}

int SDL_SetSurfaceRLE(SDL_Surface *surface, int flag)
{
	(void)surface;
	(void)flag;
	return 0;
}

int SDL_SetPaletteColors(SDL_Palette *palette, const SDL_Color *colors,
						 int firstcolor, int ncolors)
{
	if (!palette || !colors || firstcolor < 0)
		return SDL_SetError("no palette or colours");
	if (firstcolor >= palette->ncolors)
		return 0;
	if (firstcolor + ncolors > palette->ncolors)
		ncolors = palette->ncolors - firstcolor;
	memcpy(palette->colors + firstcolor, colors,
		   (size_t)ncolors * sizeof(SDL_Color));
	palette->version++;
	return 0;
}

/* ---------------------------------------------------------------- colours */

/* The palette's nearest colour, as SDL_FindColor finds it */
static Uint8 find_color(const SDL_Palette *pal, Uint8 r, Uint8 g, Uint8 b,
						Uint8 a)
{
	unsigned best = 0, best_d = ~0u;
	int i;

	for (i = 0; i < pal->ncolors; i++)
	{
		const SDL_Color *c = &pal->colors[i];
		int dr = c->r - r, dg = c->g - g, db = c->b - b, da = c->a - a;
		unsigned d = (unsigned)(dr * dr + dg * dg + db * db + da * da);

		if (d < best_d)
		{
			best_d = d;
			best = (unsigned)i;
			if (!d)
				break;
		}
	}
	return (Uint8)best;
}

Uint32 SDL_MapRGBA(const SDL_PixelFormat *f, Uint8 r, Uint8 g, Uint8 b,
				   Uint8 a)
{
	if (f->palette)
		return find_color(f->palette, r, g, b, a);
	return ((Uint32)r << f->Rshift & f->Rmask) |
		   ((Uint32)g << f->Gshift & f->Gmask) |
		   ((Uint32)b << f->Bshift & f->Bmask) |
		   ((Uint32)a << f->Ashift & f->Amask);
}

Uint32 SDL_MapRGB(const SDL_PixelFormat *f, Uint8 r, Uint8 g, Uint8 b)
{
	if (f->palette)
		return find_color(f->palette, r, g, b, 255);
	return SDL_MapRGBA(f, r, g, b, 255);
}

void SDL_GetRGBA(Uint32 pixel, const SDL_PixelFormat *f, Uint8 *r, Uint8 *g,
				 Uint8 *b, Uint8 *a)
{
	if (f->palette)
	{
		const SDL_Color *c =
			&f->palette->colors[pixel < (Uint32)f->palette->ncolors ? pixel : 0];

		*r = c->r;
		*g = c->g;
		*b = c->b;
		*a = c->a;
		return;
	}
	*r = (Uint8)((pixel & f->Rmask) >> f->Rshift);
	*g = (Uint8)((pixel & f->Gmask) >> f->Gshift);
	*b = (Uint8)((pixel & f->Bmask) >> f->Bshift);
	*a = f->Amask ? (Uint8)((pixel & f->Amask) >> f->Ashift) : 255;
}

void SDL_GetRGB(Uint32 pixel, const SDL_PixelFormat *f, Uint8 *r, Uint8 *g,
				Uint8 *b)
{
	Uint8 a;

	SDL_GetRGBA(pixel, f, r, g, b, &a);
}

/* ------------------------------------------------------------ pixel access */

static inline Uint32 get_pixel(const Uint8 *p, int bpp)
{
	switch (bpp)
	{
	case 1:
		return *p;
	case 3:
		return (Uint32)p[0] | (Uint32)p[1] << 8 | (Uint32)p[2] << 16;
	default:
		return *(const Uint32 *)p;
	}
}

static inline void put_pixel(Uint8 *p, int bpp, Uint32 v)
{
	switch (bpp)
	{
	case 1:
		*p = (Uint8)v;
		break;
	case 3:
		p[0] = (Uint8)v;
		p[1] = (Uint8)(v >> 8);
		p[2] = (Uint8)(v >> 16);
		break;
	default:
		*(Uint32 *)p = v;
	}
}

int SDL_FillRect(SDL_Surface *dst, const SDL_Rect *rect, Uint32 color)
{
	SDL_Rect r = rect ? *rect : dst->clip_rect;
	int bpp = dst->format->BytesPerPixel, x, y;

	if (!intersect(&r, &dst->clip_rect))
		return 0;
	for (y = r.y; y < r.y + r.h; y++)
	{
		Uint8 *row = (Uint8 *)dst->pixels + (size_t)y * dst->pitch;

		if (bpp == 1)
			memset(row + r.x, (int)(Uint8)color, (size_t)r.w);
		else if (bpp == 4)
		{
			/* Two pixels a store: it's memory that limits this */
			Uint32 *p = (Uint32 *)row + r.x;
			Uint64 two = (Uint64)color << 32 | color;
			int n = r.w;

			if (n > 0 && ((uintptr_t)p & 4))
			{
				*p++ = color;
				n--;
			}
			for (x = 0; x < n / 2; x++)
				((Uint64 *)p)[x] = two;
			if (n & 1)
				p[n - 1] = color;
		}
		else
		{
			for (x = r.x; x < r.x + r.w; x++)
				put_pixel(row + x * 3, 3, color);
		}
	}
	return 0;
}

/* ------------------------------------------------------------------ blits */

/* How a source pixel's colour and alpha are read: an 8-bit surface's
 * through its palette, the rest by their masks */
struct reader
{
	int bpp;
	const SDL_PixelFormat *f;
	Uint32 lut[256]; /* 8 bits: each index's colour, 0xAARRGGBB */
};

static void reader_init(struct reader *rd, const SDL_Surface *s)
{
	int i;

	rd->bpp = s->format->BytesPerPixel;
	rd->f = s->format;
	if (rd->bpp == 1)
	{
		for (i = 0; i < 256; i++)
		{
			const SDL_Color *c = &s->format->palette->colors[i];

			rd->lut[i] = (Uint32)c->a << 24 | (Uint32)c->r << 16 |
						 (Uint32)c->g << 8 | c->b;
		}
	}
}

/* The colour as 0xAARRGGBB */
static inline Uint32 read_argb(const struct reader *rd, Uint32 p)
{
	const SDL_PixelFormat *f = rd->f;

	if (rd->bpp == 1)
		return rd->lut[p & 0xff];
	return ((p & f->Rmask) >> f->Rshift) << 16 |
		   ((p & f->Gmask) >> f->Gshift) << 8 |
		   ((p & f->Bmask) >> f->Bshift) |
		   (f->Amask ? ((p & f->Amask) >> f->Ashift) << 24 : 0xff000000u);
}

static inline Uint32 write_argb(const SDL_PixelFormat *f, Uint32 c)
{
	return (c >> 16 & 0xff) << f->Rshift | (c >> 8 & 0xff) << f->Gshift |
		   (c & 0xff) << f->Bshift |
		   (f->Amask ? (c >> 24) << f->Ashift : 0);
}

/* SDL_blit_slow.c's BLEND: the source premultiplied by its alpha, then
 * the target's colour and alpha by what's left */
static inline Uint32 blend(Uint32 s, Uint32 d)
{
	unsigned sa = s >> 24, left = 255 - sa;
	unsigned sr = s >> 16 & 0xff, sg = s >> 8 & 0xff, sb = s & 0xff;
	unsigned dr = d >> 16 & 0xff, dg = d >> 8 & 0xff, db = d & 0xff,
			 da = d >> 24;

	if (sa < 255)
	{
		sr = sr * sa / 255;
		sg = sg * sa / 255;
		sb = sb * sa / 255;
	}
	dr = sr + left * dr / 255;
	dg = sg + left * dg / 255;
	db = sb + left * db / 255;
	da = sa + left * da / 255;
	return da << 24 | dr << 16 | dg << 8 | db;
}

/* src's (sx, sy, w, h) onto dst at (dx, dy), both inside their surfaces */
static void blit_rect(SDL_Surface *src, int sx, int sy, SDL_Surface *dst,
					  int dx, int dy, int w, int h, SDL_BlendMode mode,
					  Uint8 mod, int has_key, Uint32 key)
{
	const SDL_PixelFormat *sf = src->format, *df = dst->format;
	int sbpp = sf->BytesPerPixel, dbpp = df->BytesPerPixel, x, y;
	Uint32 rgb_mask = sbpp == 1 ? 0xff : ~sf->Amask;
	struct reader rd;

	/* The same 32-bit format, copied: whole rows, or all but the key */
	if (sbpp == 4 && dbpp == 4 && mode == SDL_BLENDMODE_NONE && mod == 255 &&
		sf->Rmask == df->Rmask && sf->Gmask == df->Gmask &&
		sf->Bmask == df->Bmask && sf->Amask == df->Amask)
	{
		key &= rgb_mask;
		for (y = 0; y < h; y++)
		{
			const Uint32 *s = (const Uint32 *)((const Uint8 *)src->pixels +
											   (size_t)(sy + y) * src->pitch) +
							  sx;
			Uint32 *d = (Uint32 *)((Uint8 *)dst->pixels +
								   (size_t)(dy + y) * dst->pitch) +
						dx;

			if (!has_key)
				memcpy(d, s, (size_t)w * 4);
			else
			{
				for (x = 0; x < w; x++)
				{
					if ((s[x] & rgb_mask) != key)
						d[x] = s[x];
				}
			}
		}
		return;
	}

	/* An 8-bit target: indexes copied between the same palettes, or each
	 * colour's nearest */
	if (dbpp == 1)
	{
		Uint8 map[256];
		int same = sbpp == 1 &&
				   sf->palette->ncolors == df->palette->ncolors &&
				   !memcmp(sf->palette->colors, df->palette->colors,
						   (size_t)sf->palette->ncolors * sizeof(SDL_Color));

		if (sbpp == 1)
		{
			for (x = 0; x < 256; x++)
			{
				const SDL_Color *c = &sf->palette->colors[x];

				map[x] = same ? (Uint8)x
							  : find_color(df->palette, c->r, c->g, c->b, c->a);
			}
		}
		for (y = 0; y < h; y++)
		{
			const Uint8 *s = (const Uint8 *)src->pixels +
							 (size_t)(sy + y) * src->pitch + (size_t)sx * sbpp;
			Uint8 *d = (Uint8 *)dst->pixels + (size_t)(dy + y) * dst->pitch + dx;

			for (x = 0; x < w; x++, s += sbpp)
			{
				Uint32 p = get_pixel(s, sbpp);
				Uint8 r, g, b, a;

				if (has_key && (p & rgb_mask) == (key & rgb_mask))
					continue;
				if (sbpp == 1)
					d[x] = map[p];
				else
				{
					SDL_GetRGBA(p, sf, &r, &g, &b, &a);
					d[x] = find_color(df->palette, r, g, b, a);
				}
			}
		}
		return;
	}

	/* The rest, a pixel at a time through 0xAARRGGBB */
	reader_init(&rd, src);
	key &= rgb_mask;
	for (y = 0; y < h; y++)
	{
		const Uint8 *s = (const Uint8 *)src->pixels +
						 (size_t)(sy + y) * src->pitch + (size_t)sx * sbpp;
		Uint8 *d = (Uint8 *)dst->pixels + (size_t)(dy + y) * dst->pitch +
				   (size_t)dx * dbpp;

		for (x = 0; x < w; x++, s += sbpp, d += dbpp)
		{
			Uint32 p = get_pixel(s, sbpp), c;

			if (has_key && (p & rgb_mask) == key)
				continue;
			c = read_argb(&rd, p);
			if (mod != 255)
				c = (c & 0xffffff) | ((c >> 24) * mod / 255) << 24;
			if (mode == SDL_BLENDMODE_BLEND)
			{
				Uint32 dp = get_pixel(d, dbpp);
				Uint32 dc = ((dp & df->Rmask) >> df->Rshift) << 16 |
							((dp & df->Gmask) >> df->Gshift) << 8 |
							((dp & df->Bmask) >> df->Bshift) |
							(df->Amask ? ((dp & df->Amask) >> df->Ashift) << 24
									   : 0xff000000u);

				c = blend(c, dc);
			}
			put_pixel(d, dbpp, write_argb(df, c));
		}
	}
}

int SDL_BlitSurface(SDL_Surface *src, const SDL_Rect *srcrect,
					SDL_Surface *dst, SDL_Rect *dstrect)
{
	SDL_Rect s, d, whole = { 0, 0, src->w, src->h };

	if (!src || !dst)
		return SDL_SetError("no surface");
	s = srcrect ? *srcrect : whole;
	d.x = dstrect ? dstrect->x : 0;
	d.y = dstrect ? dstrect->y : 0;
	/* SDL_UpperBlit: the source inside its surface, moving the target as
	 * much; then the target inside its clip rectangle, moving the source */
	if (s.x < 0)
	{
		d.x -= s.x;
		s.w += s.x;
		s.x = 0;
	}
	if (s.y < 0)
	{
		d.y -= s.y;
		s.h += s.y;
		s.y = 0;
	}
	if (s.x + s.w > src->w)
		s.w = src->w - s.x;
	if (s.y + s.h > src->h)
		s.h = src->h - s.y;
	d.w = s.w;
	d.h = s.h;
	{
		SDL_Rect before = d;

		if (s.w <= 0 || s.h <= 0 || !intersect(&d, &dst->clip_rect))
		{
			if (dstrect)
				dstrect->w = dstrect->h = 0;
			return 0;
		}
		s.x += d.x - before.x;
		s.y += d.y - before.y;
	}
	blit_rect(src, s.x, s.y, dst, d.x, d.y, d.w, d.h, src->blend,
			  src->alpha_mod, src->has_key, src->key);
	if (dstrect)
		*dstrect = d;
	return 0;
}

SDL_Surface *SDL_ConvertSurface(SDL_Surface *src, const SDL_PixelFormat *fmt,
								Uint32 flags)
{
	SDL_Surface *s;

	(void)flags;
	s = SDL_CreateRGBSurface(0, src->w, src->h, fmt->BitsPerPixel, fmt->Rmask,
							 fmt->Gmask, fmt->Bmask, fmt->Amask);
	if (!s)
		return NULL;
	if (fmt->palette)
		SDL_SetPaletteColors(s->format->palette, fmt->palette->colors, 0,
							 fmt->palette->ncolors);
	/* Copied as it is: no key, no blending, no alpha mod */
	blit_rect(src, 0, 0, s, 0, 0, src->w, src->h, SDL_BLENDMODE_NONE, 255, 0,
			  0);

	if (src->has_key)
	{
		Uint8 r, g, b, a;

		if (src->format->palette && s->format->palette)
			SDL_SetColorKey(s, 1, src->key);
		else if (s->format->Amask)
		{
			/* SDL_ConvertColorkeyToAlpha: the key's pixels transparent,
			 * and no key left */
			Uint32 rgb_mask = src->format->BytesPerPixel == 1
								  ? 0xff
								  : ~src->format->Amask;
			int x, y;

			for (y = 0; y < src->h; y++)
			{
				const Uint8 *sp = (const Uint8 *)src->pixels +
								  (size_t)y * src->pitch;
				Uint32 *dp = (Uint32 *)((Uint8 *)s->pixels +
										(size_t)y * s->pitch);

				for (x = 0; x < src->w; x++)
				{
					Uint32 p = get_pixel(sp + x * src->format->BytesPerPixel,
										 src->format->BytesPerPixel);

					if ((p & rgb_mask) == (src->key & rgb_mask) &&
						s->format->BytesPerPixel == 4)
						dp[x] &= ~s->format->Amask;
				}
			}
		}
		else
		{
			SDL_GetRGBA(src->key, src->format, &r, &g, &b, &a);
			SDL_SetColorKey(s, 1, SDL_MapRGB(s->format, r, g, b));
		}
	}
	s->clip_rect = src->clip_rect;
	s->alpha_mod = src->alpha_mod;
	if ((src->format->Amask && s->format->Amask) || src->alpha_mod != 255)
		s->blend = SDL_BLENDMODE_BLEND;
	return s;
}
