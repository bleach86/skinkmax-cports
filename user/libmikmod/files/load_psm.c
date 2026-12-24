/*	MikMod sound library
	(c) 1998, 1999, 2000, 2001, 2002 Miodrag Vallat and others - see file
	AUTHORS for complete list.

	This library is free software; you can redistribute it and/or modify
	it under the terms of the GNU Library General Public License as
	published by the Free Software Foundation; either version 2 of
	the License, or (at your option) any later version.

	This program is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU Library General Public License for more details.

	You should have received a copy of the GNU Library General Public
	License along with this library; if not, write to the Free Software
	Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA
	02111-1307, USA.
*/

/*==============================================================================

  Epic MegaGames MASI (PSM) module loader

  Skink Max's: the "new" PSM of Epic's Music And Sound Interface, the
  music of Jazz Jackrabbit, Epic Pinball, One Must Fall: 2097 and the
  rest of Epic's DOS games, not the older PSM16 ("PSM\xFE") nor Sinaria's
  variant. Its effects are made Scream Tracker 3's, as OpenMPT's loader
  (soundlib/Load_psm.cpp, Johannes Schultz) makes them, scaled as MASI
  played them, and played as an S3M's are. The format's layout is also
  as in libxmp's loader (src/loaders/masi_load.c, Claudio Matsuoka and
  Hipolito Carraro Jr, MIT licence).

  OpenMPT's loader is under this licence:

  Copyright (c) 2004-2026, OpenMPT Project Developers and Contributors
  Copyright (c) 1997-2003, Olivier Lapicque
  All rights reserved.

  Redistribution and use in source and binary forms, with or without
  modification, are permitted provided that the following conditions are met:
      * Redistributions of source code must retain the above copyright
        notice, this list of conditions and the following disclaimer.
      * Redistributions in binary form must reproduce the above copyright
        notice, this list of conditions and the following disclaimer in the
        documentation and/or other materials provided with the distribution.
      * Neither the name of the OpenMPT project nor the
        names of its contributors may be used to endorse or promote products
        derived from this software without specific prior written permission.

  THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
  AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
  IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
  DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
  FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
  DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
  SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
  CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
  OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
  OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

==============================================================================*/

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <string.h>

#include "mikmod_internals.h"

/*========== Module structure */

/* The file: "PSM ", its size, "FILE", then chunks, each an ID and a
   little-endian size */
#define PSM_FIRSTCHUNK 12

/* A sample's header, before its data, in its DSMP chunk */
#define PSM_SAMPLEHEADER 96

/* The most orders S3MIT_CreateOrders' lookup holds */
#define PSM_MAXORDERS 256

/* A pattern's note, as an S3M's: 255 for no note, volume or command */
typedef struct PSMNOTE {
	UBYTE note, ins, vol, cmd, inf;
} PSMNOTE;

/* Where each pattern's chunk is, by its number */
typedef struct PSMPATTERN {
	long  pos;    /* its data, after the chunk's header */
	ULONG size;
} PSMPATTERN;

/*========== Loader variables */

static PSMNOTE    *psmbuf   = NULL; /* a pattern, channel after channel */
static PSMPATTERN *patterns = NULL;

/*========== Loader code */

static ULONG PSM_ReadID(void)
{
	return _mm_read_M_ULONG(modreader);
}

#define PSM_ID(a,b,c,d) (((ULONG)(a)<<24)|((ULONG)(b)<<16)|((ULONG)(c)<<8)|(ULONG)(d))

static BOOL PSM_Test(void)
{
	UBYTE id[12];

	_mm_fseek(modreader,0,SEEK_SET);
	if(!_mm_read_UBYTES(id,12,modreader)) return 0;
	return !memcmp(id,"PSM ",4) && !memcmp(id+8,"FILE",4);
}

static BOOL PSM_Init(void)
{
	if(!(poslookup=(UBYTE*)MikMod_malloc(sizeof(UBYTE)*256))) return 0;
	memset(poslookup,-1,256);
	if(!(origpositions=(UWORD*)MikMod_calloc(PSM_MAXORDERS,sizeof(UWORD))))
		return 0;
	return 1;
}

static void PSM_Cleanup(void)
{
	MikMod_free(psmbuf);
	MikMod_free(patterns);
	MikMod_free(poslookup);
	MikMod_free(origpositions);
	psmbuf=NULL;
	patterns=NULL;
	poslookup=NULL;
	origpositions=NULL;
}

/* A pattern's number, from its ID: "P0  ", "P13 " ... -1 for Sinaria's
   "PATT0   " and anything else */
static int PSM_PatternNumber(const UBYTE *id)
{
	int t,n=0;

	if(id[0]!='P'||id[1]<'0'||id[1]>'9') return -1;
	for(t=1;t<4&&id[t]>='0'&&id[t]<='9';t++)
		n=n*10+id[t]-'0';
	for(;t<4;t++)
		if(id[t]!=' '&&id[t]) return -1;
	return n;
}

/* MASI's portamento as an S3M's, a quarter as sensitive: the smallest
   are an S3M's extra fine slides */
static UBYTE PSM_Porta(UBYTE inf)
{
	return inf<4?(inf|0xf0):(inf>>2);
}

/* A MASI effect as an S3M command (1 is A) and its info, as OpenMPT
   converts them; 255 for none. 0x29 has two more bytes, and 0x33 one */
static void PSM_ConvertEffect(UBYTE fx,UBYTE inf,UBYTE extra,PSMNOTE *n)
{
	UBYTE cmd=255;

	switch(fx) {
		/* volume slides */
		case 0x01: /* fine volume slide up */
			cmd=4; inf=((inf&0x1e)<<3)|0x0f;
			break;
		case 0x02: /* volume slide up */
			cmd=4; inf=0xf0&(inf<<3);
			break;
		case 0x03: /* fine volume slide down */
			cmd=4; inf=0xf0|(inf>>1);
			break;
		case 0x04: /* volume slide down */
			cmd=4; inf=inf<2?(inf|0xf0):((inf>>1)&0x0f);
			break;

		/* portamento */
		case 0x0b: /* fine portamento up */
			cmd=6; inf=0xf0|PSM_Porta(inf);
			break;
		case 0x0c: /* portamento up */
			cmd=6; inf=PSM_Porta(inf);
			break;
		case 0x0d: /* fine portamento down */
			cmd=5; inf=0xf0|PSM_Porta(inf);
			break;
		case 0x0e: /* portamento down */
			cmd=5; inf=PSM_Porta(inf);
			break;
		case 0x0f: /* tone portamento */
			cmd=7; inf>>=2;
			break;
		case 0x10: /* tone portamento and volume slide up */
			cmd=0xc; inf&=0xf0;
			break;
		case 0x11: /* glissando control */
			cmd=0x13; inf=0x10|(inf&0x01);
			break;
		case 0x12: /* tone portamento and volume slide down */
			cmd=0xc; inf=(inf>>4)&0x0f;
			break;
		case 0x13: /* Scream Tracker's S (which MASI crashes on) */
			cmd=0x13;
			break;

		/* vibrato */
		case 0x15: /* vibrato */
			cmd=8;
			break;
		case 0x16: /* vibrato waveform */
			cmd=0x13; inf=0x30|(inf&0x0f);
			break;
		case 0x17: /* vibrato and volume slide up */
			cmd=0xb; inf|=0xf0;
			break;
		case 0x18: /* vibrato and volume slide down */
			cmd=0xb;
			break;

		/* tremolo */
		case 0x1f: /* tremolo */
			cmd=0x12;
			break;
		case 0x20: /* tremolo waveform */
			cmd=0x13; inf=0x40|(inf&0x0f);
			break;

		/* samples */
		case 0x29: /* 3-byte sample offset: its middle byte */
			cmd=0xf; inf=extra;
			break;
		case 0x2a: /* retrigger */
			cmd=0x11;
			break;
		case 0x2b: /* note cut */
			cmd=0x13; inf=0xc0|(inf&0x0f);
			break;
		case 0x2c: /* note delay */
			cmd=0x13; inf=0xd0|(inf&0x0f);
			break;

		/* position */
		case 0x33: /* position jump, which MASI ignores */
			cmd=2; inf>>=1;
			break;
		case 0x34: /* pattern break: MASI ignores its row */
			cmd=3; inf=0;
			break;
		case 0x35: /* pattern loop */
			cmd=0x13; inf=0xb0|(inf&0x0f);
			break;
		case 0x36: /* pattern delay */
			cmd=0x13; inf=0xe0|(inf&0x0f);
			break;

		/* speed */
		case 0x3d: /* speed */
			cmd=1;
			break;
		case 0x3e: /* tempo */
			cmd=0x14;
			break;

		/* the rest */
		case 0x47: /* arpeggio */
			cmd=0xa;
			break;
		case 0x48: /* finetune */
			cmd=0x13; inf=0x20|(inf&0x0f);
			break;
		case 0x49: /* panning */
			cmd=0x13; inf=0x80|(inf&0x0f);
			break;
	}
	n->cmd=cmd;
	n->inf=cmd==255?0:inf;
}

/* One PBOD chunk into psmbuf: rows of rows, each its size then events */
static BOOL PSM_ReadPattern(const PSMPATTERN *p,UWORD rows)
{
	UWORD row;
	int t;

	for(t=0;t<rows*of.numchn;t++) {
		psmbuf[t].note=psmbuf[t].vol=psmbuf[t].cmd=255;
		psmbuf[t].ins=psmbuf[t].inf=0;
	}

	/* its size again, its ID, its rows */
	_mm_fseek(modreader,p->pos+10,SEEK_SET);
	for(row=0;row<rows;row++) {
		long end=_mm_ftell(modreader);
		UWORD size=_mm_read_I_UWORD(modreader);

		if(_mm_eof(modreader)) {
			_mm_errno=MMERR_LOADING_PATTERN;
			return 0;
		}
		end+=size;
		if(size<=2) continue;
		while(_mm_ftell(modreader)+3<=end) {
			UBYTE flags=_mm_read_UBYTE(modreader);
			UBYTE chn=_mm_read_UBYTE(modreader);
			PSMNOTE *n;

			if(chn>=of.numchn) chn=of.numchn-1;
			n=&psmbuf[chn*rows+row];
			if(flags&0x80) {
				UBYTE note=_mm_read_UBYTE(modreader);

				if(note==0xff)
					n->note=254; /* a note cut */
				else if(note<129)
					n->note=note;
			}
			if(flags&0x40)
				n->ins=_mm_read_UBYTE(modreader)+1;
			if(flags&0x20) {
				UBYTE vol=_mm_read_UBYTE(modreader);

				n->vol=((vol<127?vol:127)+1)/2;
			}
			if(flags&0x10) {
				UBYTE fx=_mm_read_UBYTE(modreader);
				UBYTE inf=_mm_read_UBYTE(modreader);
				UBYTE extra=0;

				if(fx==0x29) {
					extra=_mm_read_UBYTE(modreader);
					_mm_fseek(modreader,1,SEEK_CUR);
				} else if(fx==0x33)
					_mm_fseek(modreader,1,SEEK_CUR);
				PSM_ConvertEffect(fx,inf,extra,n);
			}
			if(_mm_eof(modreader)) {
				_mm_errno=MMERR_LOADING_PATTERN;
				return 0;
			}
		}
		_mm_fseek(modreader,end,SEEK_SET);
	}
	return 1;
}

/* A channel of psmbuf as a track */
static UBYTE *PSM_ConvertTrack(const PSMNOTE *tr,UWORD rows)
{
	UWORD t;

	UniReset();
	for(t=0;t<rows;t++) {
		UBYTE note=tr[t].note,ins=tr[t].ins,vol=tr[t].vol;

		if(ins) UniInstrument(ins-1);
		if(note!=255) {
			if(note==254) {
				UniPTEffect(0xc,0); /* note cut */
				vol=255;
			} else
				/* an octave in the high nibble, as an S3M's */
				UniNote(((note>>4)*OCTAVE)+(note&0xf));
		}
		if(vol<255) UniPTEffect(0xc,vol);
		S3MIT_ProcessCmd(tr[t].cmd,tr[t].inf,S3MIT_OLDSTYLE);
		UniNewline();
	}
	return UniDup();
}

/* A channel's panning from the OPLH table's type: 0 its own, 2
   surround, 4 the centre */
static void PSM_SetPanning(UBYTE chn,UBYTE type,int pan)
{
	if(chn>=UF_MAXCHAN) return;
	switch(type) {
		case 0:
			if(pan>=0) of.panning[chn]=pan^0x80;
			break;
		case 2:
			of.panning[chn]=PAN_SURROUND;
			break;
		case 4:
			of.panning[chn]=PAN_CENTER;
			break;
	}
}

/* The first SONG chunk's OPLH: the order list, speed, tempo, restart,
   panning and volumes, a list of opcodes MASI ran */
static BOOL PSM_ReadOPLH(ULONG size)
{
	long end=_mm_ftell(modreader)+size;
	UWORD count,chunk;
	int first=-1;

	poslookupcnt=0;
	count=_mm_read_I_UWORD(modreader);
	for(chunk=0;chunk<count&&_mm_ftell(modreader)<end;chunk++) {
		UBYTE op=_mm_read_UBYTE(modreader);
		UBYTE b[6];
		int pat;

		if(op==0) break; /* the last */
		switch(op) {
			case 0x01: /* an order */
				_mm_read_UBYTES(b,4,modreader);
				pat=PSM_PatternNumber(b);
				if(pat<0) {
					_mm_errno=MMERR_NOT_A_MODULE; /* Sinaria's */
					return 0;
				}
				/* 254 skipped, as an S3M's; 255 the end */
				if(pat!=254&&pat>=of.numpat) pat=255;
				if(poslookupcnt<PSM_MAXORDERS)
					origpositions[poslookupcnt++]=pat;
				if(first<0) first=chunk;
				break;
			case 0x02: /* play range */
				_mm_read_UBYTES(b,4,modreader);
				break;
			case 0x03: /* jump loop */
			case 0x04: /* jump line: the restart */
				pat=_mm_read_I_UWORD(modreader);
				if(first>=0&&pat>=first) of.reppos=pat-first;
				if(op==0x03) _mm_fseek(modreader,1,SEEK_CUR);
				break;
			case 0x05: /* channel flip */
				_mm_read_UBYTES(b,2,modreader);
				PSM_SetPanning(b[0],b[1],-1);
				break;
			case 0x06: /* transpose, which MASI ignores */
				_mm_fseek(modreader,1,SEEK_CUR);
				break;
			case 0x07: /* speed */
				of.initspeed=_mm_read_UBYTE(modreader);
				break;
			case 0x08: /* tempo */
				of.inittempo=_mm_read_UBYTE(modreader);
				break;
			case 0x0c: /* sample map, always the same */
				_mm_read_UBYTES(b,6,modreader);
				break;
			case 0x0d: /* a channel's panning */
				_mm_read_UBYTES(b,3,modreader);
				PSM_SetPanning(b[0],b[2],b[1]);
				break;
			case 0x0e: /* a channel's volume */
				_mm_read_UBYTES(b,2,modreader);
				if(b[0]<UF_MAXCHAN) of.chanvol[b[0]]=(b[1]>>2)+1;
				break;
			default: /* none such: MASI froze */
				_mm_errno=MMERR_NOT_A_MODULE;
				return 0;
		}
		if(_mm_eof(modreader)) {
			_mm_errno=MMERR_LOADING_HEADER;
			return 0;
		}
	}
	return 1;
}

/* The first SONG chunk: its channels, then OPLH among its sub-chunks */
static BOOL PSM_ReadSong(long pos,ULONG size)
{
	UBYTE head[11];
	long end=pos+size;

	_mm_fseek(modreader,pos,SEEK_SET);
	if(!_mm_read_UBYTES(head,11,modreader)||head[9]!=1) {
		_mm_errno=MMERR_NOT_A_MODULE; /* compressed */
		return 0;
	}
	while(_mm_ftell(modreader)+8<=end) {
		ULONG id=PSM_ReadID();
		ULONG len=_mm_read_I_ULONG(modreader);
		long next=_mm_ftell(modreader)+len;

		if(_mm_eof(modreader)) break;
		if(id==PSM_ID('O','P','L','H')&&!PSM_ReadOPLH(len)) return 0;
		_mm_fseek(modreader,next,SEEK_SET);
	}
	return 1;
}

/* A DSMP chunk: the sample's header, its data after */
static BOOL PSM_ReadSample(long pos,SAMPLE *samples)
{
	UBYTE flags,name[33],vol;
	UWORD num;
	ULONG len,start,end,freq;
	SAMPLE *q;

	_mm_fseek(modreader,pos,SEEK_SET);
	flags=_mm_read_UBYTE(modreader);
	_mm_fseek(modreader,pos+13,SEEK_SET);
	_mm_read_UBYTES(name,33,modreader);
	_mm_fseek(modreader,pos+52,SEEK_SET);
	num=_mm_read_I_UWORD(modreader);
	len=_mm_read_I_ULONG(modreader);
	start=_mm_read_I_ULONG(modreader);
	end=_mm_read_I_ULONG(modreader);
	_mm_fseek(modreader,pos+68,SEEK_SET);
	vol=_mm_read_UBYTE(modreader);
	_mm_fseek(modreader,pos+73,SEEK_SET);
	freq=_mm_read_I_ULONG(modreader)&0xffff; /* MASI's 16 bits */
	if(_mm_eof(modreader)) {
		_mm_errno=MMERR_LOADING_SAMPLEINFO;
		return 0;
	}
	if(num>=of.numsmp) return 1;

	q=&samples[num];
	q->samplename=DupStr((CHAR*)name,33,1);
	q->speed=freq;
	q->length=len;
	q->loopstart=start;
	/* an end of 0xffffffff is the sample's */
	q->loopend=end==0xffffffff?len:(end?end+1:0);
	if(q->loopend>len) q->loopend=len;
	if(q->loopstart>q->loopend) q->loopstart=q->loopend;
	q->volume=(vol+1)/2>64?64:(vol+1)/2;
	q->seekpos=pos+PSM_SAMPLEHEADER;
	/* 8 bits, signed, each the difference from the last */
	q->flags=SF_SIGNED|SF_DELTA;
	if(flags&0x80) q->flags|=SF_LOOP;
	return 1;
}

static BOOL PSM_Load(BOOL curious)
{
	long pos;
	int t,u,track=0,songs=0,samples=0;
	CHAR title[64];
	UBYTE id[8];
	SAMPLE *q;

	of.modtype=MikMod_strdup("Epic MegaGames MASI (PSM)");
	of.initspeed=6;
	of.inittempo=125;
	of.initvolume=128;
	of.bpmlimit=32;
	of.flags|=UF_ARPMEM|UF_PANNING;
	for(t=0;t<UF_MAXCHAN;t++) of.panning[t]=PAN_CENTER;
	title[0]=0;

	/* first, the patterns' numbers and the samples' */
	_mm_fseek(modreader,PSM_FIRSTCHUNK,SEEK_SET);
	of.numpat=0;
	of.numsmp=0;
	for(;;) {
		ULONG cid=PSM_ReadID();
		ULONG size=_mm_read_I_ULONG(modreader);

		if(_mm_eof(modreader)) break;
		pos=_mm_ftell(modreader);
		if(cid==PSM_ID('S','D','F','T')) {
			if(size<8||!_mm_read_UBYTES(id,8,modreader)||
			   memcmp(id,"MAINSONG",8)) {
				_mm_errno=MMERR_NOT_A_MODULE;
				return 0;
			}
		} else if(cid==PSM_ID('T','I','T','L')) {
			ULONG n=size<sizeof(title)-1?size:sizeof(title)-1;

			_mm_read_UBYTES((UBYTE*)title,n,modreader);
			title[n]=0;
		} else if(cid==PSM_ID('S','O','N','G')) {
			UBYTE head[11];

			if(!songs++&&_mm_read_UBYTES(head,11,modreader))
				of.numchn=head[10];
		} else if(cid==PSM_ID('D','S','M','P')) {
			UWORD num;

			_mm_fseek(modreader,pos+52,SEEK_SET);
			num=_mm_read_I_UWORD(modreader);
			if(num+1>of.numsmp) of.numsmp=num+1;
			samples++;
		} else if(cid==PSM_ID('P','B','O','D')) {
			int n;

			_mm_fseek(modreader,pos+4,SEEK_SET);
			_mm_read_UBYTES(id,4,modreader);
			n=PSM_PatternNumber(id);
			if(n<0||n>=254) {
				_mm_errno=MMERR_NOT_A_MODULE; /* Sinaria's */
				return 0;
			}
			if(n+1>of.numpat) of.numpat=n+1;
		}
		_mm_fseek(modreader,pos+size,SEEK_SET);
	}
	if(!songs||!of.numchn||of.numchn>UF_MAXCHAN||!of.numpat||!samples) {
		_mm_errno=MMERR_NOT_A_MODULE;
		return 0;
	}
	of.songname=DupStr(title,strlen(title),1); /* less its spaces */
	of.numins=of.numsmp;

	if(!(patterns=(PSMPATTERN*)MikMod_calloc(of.numpat,sizeof(PSMPATTERN))))
		return 0;
	if(!AllocSamples()) return 0;

	/* then all of them */
	_mm_fseek(modreader,PSM_FIRSTCHUNK,SEEK_SET);
	songs=0;
	for(;;) {
		ULONG cid=PSM_ReadID();
		ULONG size=_mm_read_I_ULONG(modreader);

		if(_mm_eof(modreader)) break;
		pos=_mm_ftell(modreader);
		if(cid==PSM_ID('S','O','N','G')) {
			if(!songs++&&!PSM_ReadSong(pos,size)) return 0;
		} else if(cid==PSM_ID('D','S','M','P')) {
			if(size<PSM_SAMPLEHEADER||!PSM_ReadSample(pos,of.samples))
				return 0;
		} else if(cid==PSM_ID('P','B','O','D')) {
			_mm_fseek(modreader,pos+4,SEEK_SET);
			_mm_read_UBYTES(id,4,modreader);
			t=PSM_PatternNumber(id);
			patterns[t].pos=pos;
			patterns[t].size=size;
		}
		_mm_fseek(modreader,pos+size,SEEK_SET);
	}

	if(!poslookupcnt) {
		_mm_errno=MMERR_NOT_A_MODULE;
		return 0;
	}
	if(!AllocPositions(poslookupcnt)) return 0;
	S3MIT_CreateOrders(curious);

	/* the patterns, a track a channel */
	of.numtrk=of.numpat*of.numchn;
	if(!AllocTracks()) return 0;
	if(!AllocPatterns()) return 0;
	for(t=0;t<of.numpat;t++) {
		UWORD rows=64;

		if(patterns[t].pos) {
			_mm_fseek(modreader,patterns[t].pos+8,SEEK_SET);
			rows=_mm_read_I_UWORD(modreader);
			if(!rows||rows>256) {
				_mm_errno=MMERR_LOADING_PATTERN;
				return 0;
			}
		}
		of.pattrows[t]=rows;
		MikMod_free(psmbuf);
		if(!(psmbuf=(PSMNOTE*)MikMod_calloc((ULONG)rows*of.numchn,sizeof(PSMNOTE))))
			return 0;
		if(patterns[t].pos) {
			if(!PSM_ReadPattern(&patterns[t],rows)) return 0;
		} else {
			for(u=0;u<rows*of.numchn;u++)
				psmbuf[u].note=psmbuf[u].vol=psmbuf[u].cmd=255;
		}
		for(u=0;u<of.numchn;u++)
			if(!(of.tracks[track++]=PSM_ConvertTrack(&psmbuf[u*rows],rows)))
				return 0;
	}

	/* the samples nothing named: silent */
	for(t=0,q=of.samples;t<of.numsmp;t++,q++)
		if(!q->seekpos) q->length=0;

	return 1;
}

static CHAR *PSM_LoadTitle(void)
{
	_mm_fseek(modreader,PSM_FIRSTCHUNK,SEEK_SET);
	for(;;) {
		ULONG cid=PSM_ReadID();
		ULONG size=_mm_read_I_ULONG(modreader);
		CHAR s[64];
		UWORD n;

		if(_mm_eof(modreader)) return NULL;
		if(cid==PSM_ID('T','I','T','L')) {
			n=size<sizeof(s)?size:sizeof(s);
			if(!_mm_read_UBYTES((UBYTE*)s,n,modreader)) return NULL;
			return DupStr(s,n,1);
		}
		_mm_fseek(modreader,size,SEEK_CUR);
	}
}

/*========== Loader information */

MIKMODAPI MLOADER load_psm={
	NULL,
	"PSM",
	"PSM (Epic MegaGames MASI)",
	PSM_Init,
	PSM_Test,
	PSM_Load,
	PSM_Cleanup,
	PSM_LoadTitle
};

/* ex:set ts=4: */
