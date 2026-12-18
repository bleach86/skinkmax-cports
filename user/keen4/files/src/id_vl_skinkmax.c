/*
Omnispeak: A Commander Keen Reimplementation
Copyright (C) 2012 David Gow <david@ingeniumdigital.com>

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
*/

/* Skink Max: the video, id_vl_null.c's 8-bit surfaces drawn in software,
 * shown on the framebuffer (libskinkmax): mode 0xD is a 320x200 mode
 * of 8 bits a pixel, the EGA's 16 colours the first 16 of the hardware's
 * palette, so the surfaces' pixels go to the screen as they are, and the
 * palette's changes (the fades) are the hardware's. Each frame is the
 * 320x200 window at the scroll position, as the EGA's panning showed it.
 */

#include <time.h>

#include <libskinkmax.h>
#include "id_sd.h"
#include "id_us.h"
#include "id_vl.h"
#include "id_vl_private.h"

#include "ck_cross.h"

#include <stdlib.h>
#include <string.h>

static int vl_sm_screenWidth;
static int vl_sm_screenHeight;

/* TODO (Overscan border):
 * - If a texture is used for offscreen rendering with scaling applied later,
 * it's better to have the borders within the texture itself.
 */

typedef struct VL_SM_Surface
{
	VL_SurfaceUsage use;
	int w, h;
	void *data;
} VL_SM_Surface;

static void VL_SM_SetVideoMode(int mode)
{
	if (mode == 0xD)
	{
		vl_sm_screenWidth = VL_EGAVGA_GFX_WIDTH;
		vl_sm_screenHeight = VL_EGAVGA_GFX_HEIGHT;
		if (SM_FbSetMode(vl_sm_screenWidth, vl_sm_screenHeight, 8) != 0)
			Quit("No 320x200 8-bit mode on the framebuffer");
	}
	else
	{
	}
}

static void VL_SM_SurfaceRect(void *dst_surface, int x, int y, int w, int h, int colour);
static void *VL_SM_CreateSurface(int w, int h, VL_SurfaceUsage usage)
{
	VL_SM_Surface *surf = (VL_SM_Surface *)malloc(sizeof(VL_SM_Surface));
	surf->w = w;
	surf->h = h;
	// 8-bit pal for now; Skink Max: and a word over, which the framebuffer
	// code reads past a row it copies from an unaligned start
	surf->data = malloc(w * h + 8);
	return surf;
}

static void VL_SM_DestroySurface(void *surface)
{
	VL_SM_Surface *surf = (VL_SM_Surface *)surface;
	if (surf->data)
		free(surf->data);
	free(surf);
}

static long VL_SM_GetSurfaceMemUse(void *surface)
{
	VL_SM_Surface *surf = (VL_SM_Surface *)surface;
	return surf->w * surf->h;
}

static void VL_SM_GetSurfaceDimensions(void *surface, int *w, int *h)
{
	VL_SM_Surface *surf = (VL_SM_Surface *)surface;
	if (w)
		*w = surf->w;
	if (h)
		*h = surf->h;
}

static void VL_SM_RefreshPaletteAndBorderColor(void *screen)
{
	uint8_t rgb[16 * 3];

	(void)screen;
	for (int i = 0; i < 16; i++)
	{
		rgb[i * 3 + 0] = VL_EGARGBColorTable[vl_emuegavgaadapter.palette[i]][0];
		rgb[i * 3 + 1] = VL_EGARGBColorTable[vl_emuegavgaadapter.palette[i]][1];
		rgb[i * 3 + 2] = VL_EGARGBColorTable[vl_emuegavgaadapter.palette[i]][2];
	}
	SM_FbSetColors(0, 16, rgb);
}

static int VL_SM_SurfacePGet(void *surface, int x, int y)
{
	VL_SM_Surface *surf = (VL_SM_Surface *)surface;
	return ((uint8_t *)surf->data)[y * surf->w + x];
}

static void VL_SM_SurfaceRect(void *dst_surface, int x, int y, int w, int h, int colour)
{
	VL_SM_Surface *surf = (VL_SM_Surface *)dst_surface;
	for (int _y = y; _y < y + h; ++_y)
	{
		memset(((uint8_t *)surf->data) + _y * surf->w + x, colour, w);
	}
}

static void VL_SM_SurfaceRect_PM(void *dst_surface, int x, int y, int w, int h, int colour, int mapmask)
{
	mapmask &= 0xF;
	colour &= mapmask;

	VL_SM_Surface *surf = (VL_SM_Surface *)dst_surface;
	for (int _y = y; _y < y + h; ++_y)
	{
		for (int _x = x; _x < x + w; ++_x)
		{
			uint8_t *p = ((uint8_t *)surf->data) + _y * surf->w + _x;
			*p &= ~mapmask;
			*p |= colour;
		}
	}
}

static void VL_SM_SurfaceToSurface(void *src_surface, void *dst_surface, int x, int y, int sx, int sy, int sw, int sh)
{
	VL_SM_Surface *surf = (VL_SM_Surface *)src_surface;
	VL_SM_Surface *dest = (VL_SM_Surface *)dst_surface;
	for (int _y = sy; _y < sy + sh; ++_y)
	{
		memcpy(((uint8_t *)dest->data) + (_y - sy + y) * dest->w + x, ((uint8_t *)surf->data) + _y * surf->w + sx, sw);
	}
}

static void VL_SM_SurfaceToSelf(void *surface, int x, int y, int sx, int sy, int sw, int sh)
{
	VL_SM_Surface *srf = (VL_SM_Surface *)surface;
	bool directionX = sx > x;
	bool directionY = sy > y;

	if (directionY)
	{
		for (int yi = 0; yi < sh; ++yi)
		{
			memmove(((uint8_t *)srf->data) + ((yi + y) * srf->w + x), ((uint8_t *)srf->data) + ((sy + yi) * srf->w + sx), sw);
		}
	}
	else
	{
		for (int yi = sh - 1; yi >= 0; --yi)
		{
			memmove(((uint8_t *)srf->data) + ((yi + y) * srf->w + x), ((uint8_t *)srf->data) + ((sy + yi) * srf->w + sx), sw);
		}
	}
}

static void VL_SM_UnmaskedToSurface(void *src, void *dst_surface, int x, int y, int w, int h)
{
	VL_SM_Surface *surf = (VL_SM_Surface *)dst_surface;
	VL_UnmaskedToPAL8(src, surf->data, x, y, surf->w, w, h);
}

static void VL_SM_UnmaskedToSurface_PM(void *src, void *dst_surface, int x, int y, int w, int h, int mapmask)
{
	VL_SM_Surface *surf = (VL_SM_Surface *)dst_surface;
	VL_UnmaskedToPAL8_PM(src, surf->data, x, y, surf->w, w, h, mapmask);
}

static void VL_SM_MaskedToSurface(void *src, void *dst_surface, int x, int y, int w, int h)
{
	VL_SM_Surface *surf = (VL_SM_Surface *)dst_surface;
	VL_MaskedToPAL8(src, surf->data, x, y, surf->w, w, h);
}

static void VL_SM_MaskedBlitToSurface(void *src, void *dst_surface, int x, int y, int w, int h)
{
	VL_SM_Surface *surf = (VL_SM_Surface *)dst_surface;
	VL_MaskedBlitClipToPAL8(src, surf->data, x, y, surf->w, w, h, surf->w, surf->h);
}

static void VL_SM_BitToSurface(void *src, void *dst_surface, int x, int y, int w, int h, int colour)
{
	VL_SM_Surface *surf = (VL_SM_Surface *)dst_surface;
	VL_1bppToPAL8(src, surf->data, x, y, surf->w, w, h, colour);
}

static void VL_SM_BitToSurface_PM(void *src, void *dst_surface, int x, int y, int w, int h, int colour, int mapmask)
{
	VL_SM_Surface *surf = (VL_SM_Surface *)dst_surface;
	VL_1bppToPAL8_PM(src, surf->data, x, y, surf->w, w, h, colour, mapmask);
}

static void VL_SM_BitXorWithSurface(void *src, void *dst_surface, int x, int y, int w, int h, int colour)
{
	VL_SM_Surface *surf = (VL_SM_Surface *)dst_surface;
	VL_1bppXorWithPAL8(src, surf->data, x, y, surf->w, w, h, colour);
}

static void VL_SM_BitBlitToSurface(void *src, void *dst_surface, int x, int y, int w, int h, int colour)
{
	VL_SM_Surface *surf = (VL_SM_Surface *)dst_surface;
	VL_1bppBlitToPAL8(src, surf->data, x, y, surf->w, w, h, colour);
}

static void VL_SM_BitInvBlitToSurface(void *src, void *dst_surface, int x, int y, int w, int h, int colour)
{
	VL_SM_Surface *surf = (VL_SM_Surface *)dst_surface;
	VL_1bppInvBlitClipToPAL8(src, surf->data, x, y, surf->w, w, h, surf->w, surf->h, colour);
}

static int VL_SM_GetActiveBufferId(void *surface)
{
	(void)surface;
	return 0;
}

static int VL_SM_GetNumBuffers(void *surface)
{
	(void)surface;
	return 1;
}

static void VL_SM_SyncBuffers(void *surface)
{
	(void)surface;
}

static void VL_SM_UpdateRect(void *surface, int x, int y, int w, int h)
{
	(void)surface;
	(void)x;
	(void)y;
	(void)w;
	(void)h;
}


static void VL_SM_ScrollSurface(void *surface, int x, int y)
{
	VL_SM_Surface *surf = (VL_SM_Surface *)surface;
	int dx = 0, dy = 0, sx = 0, sy = 0;
	int w = surf->w - CK_Cross_max(x, -x), h = surf->h - CK_Cross_max(y, -y);
	if (x > 0)
	{
		dx = 0;
		sx = x;
	}
	else
	{
		dx = -x;
		sx = 0;
	}
	if (y > 0)
	{
		dy = 0;
		sy = y;
	}
	else
	{
		dy = -y;
		sy = 0;
	}
	VL_SM_SurfaceToSelf(surface, dx, dy, sx, sy, w, h);
}

static void VL_SM_Present(void *surface, int scrlX, int scrlY, bool singleBuffered)
{
	VL_SM_Surface *surf = (VL_SM_Surface *)surface;

	(void)singleBuffered;
	SM_FbPresent((const uint8_t *)surf->data + scrlY * surf->w + scrlX, surf->w);
}

void VL_SM_FlushParams()
{
}

// Skink Max: a 70th of a second each, as the SDL backends wait; none is a
// millisecond's sleep, so that the loops waiting on input leave the CPU
// to the sound's timer
void VL_SM_WaitVBLs(int vbls)
{
	long ns = vbls > 0 ? vbls * 1000000000L / 70 : 1000000L;
	struct timespec ts = {ns / 1000000000L, ns % 1000000000L};

	nanosleep(&ts, NULL);
}

// Unfortunately, we can't take advantage of designated initializers in C++.
VL_Backend vl_sm_backend =
	{
		/*.setVideoMode =*/&VL_SM_SetVideoMode,
		/*.createSurface =*/&VL_SM_CreateSurface,
		/*.destroySurface =*/&VL_SM_DestroySurface,
		/*.getSurfaceMemUse =*/&VL_SM_GetSurfaceMemUse,
		/*.getSurfaceDimensions =*/&VL_SM_GetSurfaceDimensions,
		/*.refreshPaletteAndBorderColor =*/&VL_SM_RefreshPaletteAndBorderColor,
		/*.surfacePGet =*/&VL_SM_SurfacePGet,
		/*.surfaceRect =*/&VL_SM_SurfaceRect,
		/*.surfaceRect_PM =*/&VL_SM_SurfaceRect_PM,
		/*.surfaceToSurface =*/&VL_SM_SurfaceToSurface,
		/*.surfaceToSelf =*/&VL_SM_SurfaceToSelf,
		/*.unmaskedToSurface =*/&VL_SM_UnmaskedToSurface,
		/*.unmaskedToSurface_PM =*/&VL_SM_UnmaskedToSurface_PM,
		/*.maskedToSurface =*/&VL_SM_MaskedToSurface,
		/*.maskedBlitToSurface =*/&VL_SM_MaskedBlitToSurface,
		/*.bitToSurface =*/&VL_SM_BitToSurface,
		/*.bitToSurface_PM =*/&VL_SM_BitToSurface_PM,
		/*.bitXorWithSurface =*/&VL_SM_BitXorWithSurface,
		/*.bitBlitToSurface =*/&VL_SM_BitBlitToSurface,
		/*.bitInvBlitToSurface =*/&VL_SM_BitInvBlitToSurface,
		/*.scrollSurface =*/&VL_SM_ScrollSurface,
		/*.present =*/&VL_SM_Present,
		/*.getActiveBufferId =*/&VL_SM_GetActiveBufferId,
		/*.getNumBuffers =*/&VL_SM_GetNumBuffers,
		/*.syncBuffers =*/&VL_SM_SyncBuffers,
		/*.updateRect =*/&VL_SM_UpdateRect,
		/*.flushParams =*/&VL_SM_FlushParams,
		/*.waitVBLs =*/&VL_SM_WaitVBLs};

VL_Backend *VL_Impl_GetBackend()
{
	return &vl_sm_backend;
}
