/*
 * Intenseflow on Skink Max: SDL 3's surfaces, palettes and window
 * (SDL3/SDL_video.h), the game's own: 8 bits a pixel, in memory; the
 * window is the screen, id_vl.cpp's mode.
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

#include <errno.h>

#include <SDL3/SDL.h>

/* --------------------------------------------------------------- surfaces */

SDL_Surface *SDL_CreateSurface(int width, int height, SDL_PixelFormat format)
{
	SDL_Surface *s;

	if (format != SDL_PIXELFORMAT_INDEX8 || width <= 0 || height <= 0)
	{
		SDL_SetError("only 8-bit surfaces");
		return NULL;
	}
	s = calloc(1, sizeof(*s));
	if (!s)
		return NULL;
	s->format = format;
	s->w = width;
	s->h = height;
	s->pitch = (width + 7) & ~7; /* rows of whole 64-bit words */
	s->pixels = calloc((size_t)s->pitch, (size_t)height);
	s->refcount = 1;
	if (!s->pixels)
	{
		free(s);
		SDL_SetError("no memory for a %dx%d surface", width, height);
		return NULL;
	}
	return s;
}

void SDL_DestroySurface(SDL_Surface *surface)
{
	if (!surface)
		return;
	free(surface->pixels);
	free(surface);
}

bool SDL_LockSurface(SDL_Surface *surface)
{
	return surface != NULL;
}

void SDL_UnlockSurface(SDL_Surface *surface)
{
	(void)surface;
}

/* r, clipped to a w x h surface; whether anything's left */
static bool clip(SDL_Rect *r, int w, int h)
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

bool SDL_FillSurfaceRect(SDL_Surface *dst, const SDL_Rect *rect, Uint32 color)
{
	SDL_Rect r = { 0, 0, 0, 0 };
	int y;

	if (!dst)
		return false;
	if (rect)
		r = *rect;
	else
	{
		r.w = dst->w;
		r.h = dst->h;
	}
	if (!clip(&r, dst->w, dst->h))
		return true;
	for (y = r.y; y < r.y + r.h; y++)
		memset((Uint8 *)dst->pixels + (size_t)y * dst->pitch + r.x, (int)color,
			   (size_t)r.w);
	return true;
}

bool SDL_BlitSurface(SDL_Surface *src, const SDL_Rect *srcrect,
					 SDL_Surface *dst, const SDL_Rect *dstrect)
{
	SDL_Rect s = { 0, 0, 0, 0 }, d;
	int y;

	if (!src || !dst)
		return false;
	if (srcrect)
		s = *srcrect;
	else
	{
		s.w = src->w;
		s.h = src->h;
	}
	if (!clip(&s, src->w, src->h))
		return true;
	d.x = dstrect ? dstrect->x : 0;
	d.y = dstrect ? dstrect->y : 0;
	d.w = s.w;
	d.h = s.h;
	/* What clipping the destination takes off, off the source too */
	if (d.x < 0)
		s.x -= d.x;
	if (d.y < 0)
		s.y -= d.y;
	if (!clip(&d, dst->w, dst->h))
		return true;
	if (src == dst && s.x == d.x && s.y == d.y)
		return true;
	for (y = 0; y < d.h; y++)
		memmove((Uint8 *)dst->pixels + (size_t)(d.y + y) * dst->pitch + d.x,
				(const Uint8 *)src->pixels + (size_t)(s.y + y) * src->pitch +
					s.x,
				(size_t)d.w);
	return true;
}

/* id_vl.cpp's palette, the screen's */
extern SDL_Color curpal[256];

static void put16(FILE *f, unsigned v)
{
	fputc(v & 0xff, f);
	fputc((v >> 8) & 0xff, f);
}

static void put32(FILE *f, unsigned long v)
{
	put16(f, v & 0xffff);
	put16(f, (v >> 16) & 0xffff);
}

bool SDL_SaveBMP(SDL_Surface *surface, const char *file)
{
	unsigned row = ((unsigned)surface->w + 3) & ~3u;
	unsigned long image = (unsigned long)row * surface->h;
	FILE *f;
	int y, i;

	f = fopen(file, "wb");
	if (!f)
	{
		SDL_SetError("%s: %s", file, strerror(errno));
		return false;
	}
	/* File header, then BITMAPINFOHEADER, the palette, the rows bottom up */
	fputs("BM", f);
	put32(f, 14 + 40 + 1024 + image);
	put32(f, 0);
	put32(f, 14 + 40 + 1024);
	put32(f, 40);
	put32(f, (unsigned long)surface->w);
	put32(f, (unsigned long)surface->h);
	put16(f, 1);
	put16(f, 8);
	put32(f, 0);
	put32(f, image);
	put32(f, 2835);
	put32(f, 2835);
	put32(f, 256);
	put32(f, 0);
	for (i = 0; i < 256; i++)
	{
		fputc(curpal[i].b, f);
		fputc(curpal[i].g, f);
		fputc(curpal[i].r, f);
		fputc(0, f);
	}
	for (y = surface->h - 1; y >= 0; y--)
	{
		fwrite((Uint8 *)surface->pixels + (size_t)y * surface->pitch, 1,
			   (size_t)surface->w, f);
		for (i = surface->w; i < (int)row; i++)
			fputc(0, f);
	}
	if (fclose(f) != 0)
	{
		SDL_SetError("%s: %s", file, strerror(errno));
		return false;
	}
	return true;
}

SDL_Palette *SDL_CreatePalette(int ncolors)
{
	SDL_Palette *p = calloc(1, sizeof(*p));

	if (!p)
		return NULL;
	p->colors = calloc((size_t)ncolors, sizeof(SDL_Color));
	if (!p->colors)
	{
		free(p);
		return NULL;
	}
	p->ncolors = ncolors;
	return p;
}

bool SDL_SetPaletteColors(SDL_Palette *palette, const SDL_Color *colors,
						  int firstcolor, int ncolors)
{
	if (!palette || firstcolor < 0 || firstcolor + ncolors > palette->ncolors)
		return false;
	memcpy(palette->colors + firstcolor, colors,
		   (size_t)ncolors * sizeof(SDL_Color));
	return true;
}

bool SDL_SetSurfacePalette(SDL_Surface *surface, SDL_Palette *palette)
{
	(void)palette;
	return surface != NULL;
}

void SDL_DestroyPalette(SDL_Palette *palette)
{
	if (!palette)
		return;
	free(palette->colors);
	free(palette);
}

/* ----------------------------------------------------------------- window */

SDL_WindowID SDL_GetWindowID(SDL_Window *window)
{
	(void)window;
	return 1;
}

/* id_vl.cpp's mode */
extern unsigned screenWidth, screenHeight;

bool SDL_GetWindowSize(SDL_Window *window, int *w, int *h)
{
	(void)window;
	if (w)
		*w = (int)screenWidth;
	if (h)
		*h = (int)screenHeight;
	return true;
}

bool SDL_SetWindowSize(SDL_Window *window, int w, int h)
{
	(void)window;
	(void)w;
	(void)h;
	return true;
}

bool SDL_SetWindowFullscreen(SDL_Window *window, bool fullscreen)
{
	(void)window;
	(void)fullscreen;
	return true;
}

bool SDL_SyncWindow(SDL_Window *window)
{
	(void)window;
	return true;
}
