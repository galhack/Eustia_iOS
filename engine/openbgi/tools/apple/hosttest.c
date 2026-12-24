/*
 * This file is part of OpenBGI (https://openbgi.net).
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * hosttest.c - a command-line host for the Apple back end on macOS
 *              ("make apple" -> bin/openbgi-hosttest): it does what the
 *              iOS / tvOS / visionOS application does - start the engine
 *              on its thread through inc/bgi/apple_host.h, feed it input -
 *              with a scripted pointer instead of a touch screen, and
 *              writes the window image out instead of drawing it.
 *
 *   openbgi-hosttest GAME_DIR [options]
 *     --seconds=N        end after N seconds (default 30)
 *     --script="..."     wait S | move X Y | click X Y | rclick X Y |
 *                        key VK | keydown VK | keyup VK | wheel D | shot FILE
 *     --shot=FILE        the last picture, written when the time is up
 *     --overlay=DIR      loose files shadowing the game (a translation patch)
 *     --font=FILE        a font file to register (the patch's font.ttf)
 *     --save=DIR         the save directory (UserData, BGI.gdb)
 *     --chinese          force GBK (the Chinese patch); without it the encoding
 *                        is detected from the game's data01000.arc
 *     --sjis             force Shift-JIS (the original)
 *     --args="..."       options for Engine_Main
 *     --movie=ARC:NAME   no engine: play the movie NAME of the archive ARC
 *                        through the back end's player (OS_MovieOpenRange)
 *                        and write a picture of it every second as
 *                        movieN.png in the current directory (--size=WxH
 *                        sets the picture rectangle, default 1280x720)
 *     --autoplay=1221... unattended story walkthrough: click START after the
 *                        boot warning, hold Ctrl to fast-forward, and at
 *                        each story choice click option 1 or 2 following the
 *                        digit string (one digit per encountered choice)
 *     --autoplay-dir=DIR screenshots for the autoplayer: choice-NN.png when
 *                        each selection menu is detected and final.png when
 *                        the run ends (DIR must already exist)
 *
 * The pictures are written as PNG through ImageIO, with the movie frame
 * drawn over the window image when a movie plays.
 */
#include "bgi/apple_host.h"
#include "bgi/os.h"

#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>

static volatile int gEnded = -1000;
static int gMovieW = 1280, gMovieH = 720; // the --movie picture rectangle (--size)

static void OnEnd(int code)
{
	gEnded = code;
}

static int OnMessageBox(const char* text, const char* caption, uint32_t flags)
{
	fprintf(stderr, "hosttest: message box [%s] %s -> default\n", caption, text);
	(void)flags;
	return -1; // the back end answers with the default button
}

static double Now(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec + ts.tv_nsec / 1e9;
}

// the window image (and the movie over it) as a PNG file
static void WriteShot(const char* path)
{
	AppleHostFrame_t f;
	AppleHostMovieFrame_t m;
	uint32_t* copy;
	int playing = 0, x, y;
	CGColorSpaceRef rgb;
	CGContextRef ctx;
	CGImageRef img;
	CFURLRef url;
	CGImageDestinationRef dst;
	if(!AppleHost_LockFrame(0, &f))
	{
		fprintf(stderr, "hosttest: no picture yet\n");
		return;
	}
	copy = (uint32_t*)malloc((size_t)f.width * f.height * 4);
	memcpy(copy, f.pixels, (size_t)f.width * f.height * 4);
	AppleHost_UnlockFrame();
	if(AppleHost_LockMovieFrame(0, &m, &playing))
	{ // nearest neighbour into the movie's rectangle
		for(y = 0; y < m.h; y++)
			for(x = 0; x < m.w; x++)
			{
				int dx = m.x + x, dy = m.y + y;
				if(dx < 0 || dy < 0 || dx >= f.width || dy >= f.height)
					continue;
				copy[(size_t)dy * f.width + dx] = m.pixels[(size_t)(y * m.height / m.h) * m.width + x * m.width / m.w];
			}
		AppleHost_UnlockMovieFrame();
	}
	for(x = 0; x < f.width * f.height; x++)
		copy[x] |= 0xff000000u;
	rgb = CGColorSpaceCreateDeviceRGB();
	ctx = CGBitmapContextCreate(copy, (size_t)f.width, (size_t)f.height, 8, (size_t)f.width * 4, rgb,
		kCGImageAlphaNoneSkipFirst | kCGBitmapByteOrder32Little);
	img = CGBitmapContextCreateImage(ctx);
	url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8*)path, (CFIndex)strlen(path), false);
	dst = CGImageDestinationCreateWithURL(url, CFSTR("public.png"), 1, NULL);
	CGImageDestinationAddImage(dst, img, NULL);
	if(!CGImageDestinationFinalize(dst))
		fprintf(stderr, "hosttest: cannot write %s\n", path);
	else
		fprintf(stderr, "hosttest: wrote %s (%dx%d)%s\n", path, f.width, f.height, playing ? " with the movie" : "");
	CFRelease(dst);
	CFRelease(url);
	CGImageRelease(img);
	CGContextRelease(ctx);
	CGColorSpaceRelease(rgb);
	free(copy);
}

// the value of --name=value, NULL when absent; --name alone gives ""
static const char* Opt(int argc, char** argv, const char* name)
{
	size_t n = strlen(name);
	int i;
	for(i = 2; i < argc; i++)
		if(strncmp(argv[i], name, n) == 0 && (argv[i][n] == '=' || argv[i][n] == 0))
			return argv[i][n] == '=' ? argv[i] + n + 1 : "";
	return NULL;
}

/* The absolute offset and size of `name` in the archive `arc` (a BURIKO
 * ARC20, 0x80-byte records with 0x60-byte names, or a PackFile, 32-byte
 * records with 16-byte names); 1 when found. */
static int ArcFind(const char* arc, const char* name, uint32_t* off, uint32_t* size)
{
	FILE* f = fopen(arc, "rb");
	uint8_t hdr[16], e[0x80];
	uint32_t n, i, rec, nameLen, base;
	int found = 0;
	if(!f)
		return 0;
	if(fread(hdr, 1, 16, f) != 16 ||
		(memcmp(hdr, "BURIKO ARC20", 12) != 0 && memcmp(hdr, "PackFile    ", 12) != 0))
	{
		fclose(f);
		return 0;
	}
	rec = memcmp(hdr, "BURIKO ARC20", 12) == 0 ? 0x80 : 0x20;
	nameLen = rec == 0x80 ? 0x60 : 16;
	n = hdr[12] | hdr[13] << 8 | hdr[14] << 16 | (uint32_t)hdr[15] << 24;
	base = 16 + n * rec;
	for(i = 0; i < n && fread(e, 1, rec, f) == rec; i++)
		if(strncasecmp((const char*)e, name, nameLen) == 0 && strlen(name) <= nameLen)
		{
			*off = base + (e[nameLen] | e[nameLen + 1] << 8 | e[nameLen + 2] << 16 | (uint32_t)e[nameLen + 3] << 24);
			*size = e[nameLen + 4] | e[nameLen + 5] << 8 | e[nameLen + 6] << 16 | (uint32_t)e[nameLen + 7] << 24;
			found = 1;
			break;
		}
	fclose(f);
	return found;
}

static void SilentFill(void* user, int16_t* samples, int frames)
{
	(void)user;
	memset(samples, 0, (size_t)frames * 4);
}

// --movie: the player alone, a picture per second
static int MovieTest(const char* spec, double seconds)
{
	char arc[1024], *colon;
	uint32_t off, size;
	int32_t length = 0;
	int i, r;
	snprintf(arc, sizeof arc, "%s", spec);
	colon = strrchr(arc, ':');
	if(!colon)
		return 2;
	*colon = 0;
	if(!ArcFind(arc, colon + 1, &off, &size))
	{
		fprintf(stderr, "hosttest: %s not in %s\n", colon + 1, arc);
		return 1;
	}
	OS_Init();
	OS_AudioStart(44100, SilentFill, NULL);
	r = OS_MovieOpenRange(arc, off, size);
	fprintf(stderr, "hosttest: open %s at %u (%u bytes): %d\n", colon + 1, off, size, r);
	if(r != OS_MOVIE_OK && r != OS_MOVIE_AUDIO_NOT_RENDERED)
		return 1;
	/* the picture rectangle: the game's client size by default (Aiyoku no
	 * Eustia is 1280 x 720), or --size=WxH for another game */
	if(!OS_MovieStart(0, 0, gMovieW, gMovieH, 0, &length))
		return 1;
	fprintf(stderr, "hosttest: length %d ms\n", (int)length);
	for(i = 1; i <= (int)seconds; i++)
	{
		AppleHostMovieFrame_t m;
		int playing;
		usleep(1000000);
		if(AppleHost_LockMovieFrame(0, &m, &playing))
		{
			char path[64];
			uint32_t* copy = (uint32_t*)malloc((size_t)m.width * m.height * 4);
			CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
			CGContextRef ctx;
			CGImageRef img;
			CFURLRef url;
			CGImageDestinationRef dst;
			memcpy(copy, m.pixels, (size_t)m.width * m.height * 4);
			AppleHost_UnlockMovieFrame();
			ctx = CGBitmapContextCreate(copy, (size_t)m.width, (size_t)m.height, 8, (size_t)m.width * 4, rgb,
				kCGImageAlphaNoneSkipFirst | kCGBitmapByteOrder32Little);
			img = CGBitmapContextCreateImage(ctx);
			snprintf(path, sizeof path, "movie%d.png", i);
			url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8*)path, (CFIndex)strlen(path), false);
			dst = CGImageDestinationCreateWithURL(url, CFSTR("public.png"), 1, NULL);
			CGImageDestinationAddImage(dst, img, NULL);
			CGImageDestinationFinalize(dst);
			CFRelease(dst);
			CFRelease(url);
			CGImageRelease(img);
			CGContextRelease(ctx);
			CGColorSpaceRelease(rgb);
			free(copy);
			fprintf(stderr, "hosttest: %s (%dx%d), running %d\n", path, m.width, m.height, OS_MovieIsRunning());
		}
	}
	OS_MovieStop();
	OS_AudioStop();
	return 0;
}

/*
 * Story-choice detector for --autoplay.  A choice menu draws the same
 * ornate gold frame in the centre of every story selection overlay.
 * Whole-region colour counts failed on the Licia route, whose bright CG
 * sits behind the translucent menu and inflated the count; a save/confirm
 * dialog or battle effect can also resemble gold.  These 60 fixed points
 * lie on the actual frame ornaments.  They were measured from captured
 * menus over five different backgrounds (including the bright Licia one):
 * all 60 match on real story menus, 0 match on ordinary dialogue, title,
 * save/confirm dialogs or unrelated menus, and a bright explosion matched
 * only 10.  Requiring 50/60 keeps menu detection independent of artwork.
 */
static const short kChoiceBorder[][2] = {
	{236, 297}, {250, 298}, {368, 299}, {1049, 299}, {227, 301}, {898, 301},
	{264, 302}, {974, 302}, {388, 303}, {297, 304}, {293, 305}, {291, 306},
	{288, 307}, {284, 308}, {343, 309}, {334, 310}, {262, 311}, {1014, 311},
	{256, 313}, {318, 314}, {922, 315}, {1059, 318}, {1025, 324}, {1028, 330},
	{1032, 334}, {1047, 338}, {1044, 344}, {1041, 351}, {1046, 354}, {238, 361},
	{1046, 370}, {1048, 378}, {226, 389}, {225, 397}, {1035, 404}, {1042, 413},
	{235, 421}, {1039, 428}, {1042, 436}, {1047, 442}, {1051, 447}, {224, 453},
	{250, 458}, {244, 463}, {1027, 464}, {253, 466}, {251, 469}, {1028, 471},
	{992, 473}, {944, 474}, {950, 475}, {1046, 476}, {249, 478}, {999, 478},
	{927, 479}, {290, 480}, {311, 481}, {356, 482}, {972, 483}, {980, 484},
};

static int ChoiceVisible(int* outHits, int* outTotal)
{
	AppleHostFrame_t f;
	int hits = 0, i, total = (int)(sizeof kChoiceBorder / sizeof kChoiceBorder[0]);
	if(!AppleHost_LockFrame(0, &f) || f.width < 640 || f.height < 360)
		return 0;
	for(i = 0; i < total; i++)
	{
		int x = f.width * kChoiceBorder[i][0] / 1280, y = f.height * kChoiceBorder[i][1] / 720;
		uint32_t p = (uint32_t)f.pixels[(size_t)y * (size_t)(f.pitch / 4) + (size_t)x];
		int r = (int)((p >> 16) & 0xff), g = (int)((p >> 8) & 0xff), b = (int)(p & 0xff);
		if(r > 174 && g > 120 && b < 185 && g - b > 25 && r - g < 115)
			hits++;
	}
	AppleHost_UnlockFrame();
	if(outHits)
		*outHits = hits;
	if(outTotal)
		*outTotal = total;
	return hits >= 50;
}

/* The game's own compact "save progress?" / confirm dialog has the same
 * gold skin but a smaller frame: left/right ornaments around x=365..440
 * and x=840..920, with top and bottom scrolls.  The four-edge count is
 * distinct from story choices (which have almost no gold at these spots)
 * and from bright artwork. */
static int DialogVisible(int* outTotal)
{
	AppleHostFrame_t f;
	int left = 0, right = 0, top = 0, bottom = 0, x, y;
	if(!AppleHost_LockFrame(0, &f) || f.width < 640 || f.height < 360)
		return 0;
	for(y = f.height * 140 / 720; y < f.height * 400 / 720; y++)
		for(x = f.width * 350 / 1280; x < f.width * 930 / 1280; x++)
		{
			uint32_t p = (uint32_t)f.pixels[(size_t)y * (size_t)(f.pitch / 4) + (size_t)x];
			int r = (int)((p >> 16) & 0xff), g = (int)((p >> 8) & 0xff), b = (int)(p & 0xff);
			if(!(r > 190 && g > 140 && b < 165 && g - b > 35 && r - g < 95))
				continue;
			if(y >= f.height * 170 / 720 && y < f.height * 370 / 720)
			{
				if(x >= f.width * 365 / 1280 && x < f.width * 440 / 1280)
					left++;
				if(x >= f.width * 840 / 1280 && x < f.width * 920 / 1280)
					right++;
			}
			if(y >= f.height * 145 / 720 && y < f.height * 195 / 720 && x >= f.width * 430 / 1280 && x < f.width * 860 / 1280)
				top++;
			if(y >= f.height * 350 / 720 && x >= f.width * 430 / 1280 && x < f.width * 860 / 1280)
				bottom++;
		}
	AppleHost_UnlockFrame();
	if(outTotal)
		*outTotal = left + right + top + bottom;
	/* Gold battle effects and credits can fill the region; the dialog's thin
	 * static frame stays inside these upper bounds (a captured real prompt
	 * measured 324 / 312 / 166 / 261 for left / right / top / bottom). */
	return left > 150 && left < 900 && right > 150 && right < 900 && top > 100 && top < 500 && bottom > 150 && bottom < 700;
}

static void AutoClick(int x, int y)
{
	AppleHost_PointerMove(x, y);
	usleep(350000);
	AppleHost_PointerButton(0, 1, x, y);
	usleep(70000);
	AppleHost_PointerButton(0, 0, x, y);
}

static void AutoShot(const char* dir, const char* name)
{
	char path[1200];
	if(!dir || !*dir)
		return;
	snprintf(path, sizeof path, "%s/%s.png", dir, name);
	WriteShot(path);
}

/* Unattended walkthrough: boot -> START -> hold Ctrl -> choose each menu.
 * The choices string is consumed one digit per REAL menu; reaching the stop
 * with unconsumed digits is fine (a route can end early), while running out
 * of digits or a menu that does not dismiss pauses for diagnosis and is
 * reported as an error. */
static int AutoPlay(const char* choices, const char* dir, double deadline)
{
	const char* plan = choices;
	double start = Now(), titleAt = start + 31.0, nextCtrlAt = 0, nextReport = start + 30, nextNudgeAt = 0;
	double pendingAt = 0, lastClickAt = 0;
	int begun = 0, ctrl = 0, inMenu = 0, pending = 0, pendingY = 0, menus = 0, picked = 0, retries = 0, failed = 0;
	int inDialog = 0, dialogs = 0;
	double nextDialogClickAt = 0;
	if(!choices || !*choices)
	{
		fprintf(stderr, "hosttest autoplay: --autoplay needs a non-empty choice string (digits 1/2)\n");
		return 2;
	}
	for(; *choices; choices++)
		if(*choices != '1' && *choices != '2')
		{
			fprintf(stderr, "hosttest autoplay: choices may only contain 1 and 2\n");
			return 2;
		}
	while(Now() < deadline && gEnded == -1000)
	{
		double now = Now();
		if(!begun && now >= titleAt)
		{
			fprintf(stderr, "hosttest autoplay: %.1fs click START\n", now - start);
			AutoClick(660, 328);
			begun = 1;
			nextCtrlAt = now + 10.0;
		}
		if(begun && !ctrl && !inMenu && nextCtrlAt > 0 && now >= nextCtrlAt)
		{
			AppleHost_Key(17, 1);
			ctrl = 1;
			nextCtrlAt = 0;
			fprintf(stderr, "hosttest autoplay: %.1fs hold Ctrl, %zu choice(s) planned\n", now - start, strlen(plan));
		}
		if(begun && (ctrl || inMenu || inDialog))
		{
			int hits = 0, total = 0;
			int visible = ChoiceVisible(&hits, &total);
			if(visible && !inMenu)
			{
				char pick = picked < (int)strlen(plan) ? plan[picked] : 0;
				inMenu = 1;
				retries = 0;
				if(ctrl)
				{
					AppleHost_Key(17, 0);
					ctrl = 0;
				}
				menus++;
				if(!pick)
				{
					fprintf(stderr, "hosttest autoplay: menu %d at %.1fs has no planned choice (need more digits)\n", menus,
						now - start);
					failed = 1;
					break;
				}
				{
					char name[64];
					snprintf(name, sizeof name, "choice-%02d", menus);
					AutoShot(dir, name);
				}
				pendingY = pick == '1' ? 378 : 432;
				pending = 1;
				pendingAt = now + 0.6;
				picked++;
				fprintf(stderr, "hosttest autoplay: %.1fs choice %d menu border=(%d/%d) -> option %c\n", now - start, menus,
					hits, total, pick);
			}
			if(inMenu && pending && now >= pendingAt)
			{
				fprintf(stderr, "hosttest autoplay: %.1fs click option at 640,%d\n", now - start, pendingY);
				AutoClick(640, pendingY);
				lastClickAt = Now();
				pending = 0;
			}
			else if(inMenu && !pending)
			{
				if(!visible && now - lastClickAt > 0.7)
				{
					inMenu = 0;
					nextCtrlAt = now + 0.4;
					fprintf(stderr, "hosttest autoplay: %.1fs selection accepted, resume Ctrl\n", now - start);
				}
				else if(visible && now - lastClickAt > 4.0 && retries < 2)
				{
					retries++;
					pending = 1;
					pendingAt = now + 0.2;
					fprintf(stderr, "hosttest autoplay: %.1fs menu still visible, retry click\n", now - start);
				}
				else if(visible && now - lastClickAt > 12.0)
				{
					fprintf(stderr, "hosttest autoplay: menu %d stuck for 12s at %.1fs\n", menus, now - start);
					failed = 1;
					break;
				}
			}
			else if(!inMenu)
			{
				int gold = 0;
				int dialog = DialogVisible(&gold);
				if(dialog && !inDialog)
				{
					char name[64];
					inDialog = 1;
					dialogs++;
					if(ctrl)
					{
						AppleHost_Key(17, 0);
						ctrl = 0;
					}
					nextCtrlAt = 0;
					nextDialogClickAt = now + 0.5;
					snprintf(name, sizeof name, "dialog-%02d", dialogs);
					AutoShot(dir, name);
					fprintf(stderr, "hosttest autoplay: %.1fs confirm dialog %d (gold=%d), will choose No\n", now - start, dialogs, gold);
				}
				else if(inDialog && dialog && now >= nextDialogClickAt)
				{
					fprintf(stderr, "hosttest autoplay: %.1fs click dialog No at 768,332\n", now - start);
					AutoClick(768, 332);
					nextDialogClickAt = now + 1.5;
				}
				else if(inDialog && !dialog)
				{
					inDialog = 0;
					nextCtrlAt = now + 0.5;
					fprintf(stderr, "hosttest autoplay: %.1fs dialog dismissed, resume Ctrl\n", now - start);
				}
			}
		}
		/* Some event animations do not advance on Ctrl alone.  A left tap
		 * in the message area advances them; real choice menus have already
		 * been caught above and pause the fast-forward first. */
		if(begun && ctrl && !inMenu && !inDialog && now >= nextNudgeAt)
		{
			AppleHost_PointerMove(640, 560);
			AppleHost_PointerButton(0, 1, 640, 560);
			usleep(25000);
			AppleHost_PointerButton(0, 0, 640, 560);
			nextNudgeAt = now + 0.08;
		}
		if(now >= nextReport)
		{
			char name[64];
			snprintf(name, sizeof name, "progress-%03d", (int)((now - start) / 30.0));
			AutoShot(dir, name);
			fprintf(stderr, "hosttest autoplay: %.1fs progress menus=%d choices=%d dialogs=%d ctrl=%d\n", now - start, menus, picked,
				dialogs, ctrl);
			nextReport = now + 30.0;
		}
		usleep(50000);
	}
	if(ctrl)
		AppleHost_Key(17, 0);
	AutoShot(dir, "final");
	fprintf(stderr, "hosttest autoplay: stopped at %.1fs, menus=%d, used %d of %zu digits, engineEnded=%d, failed=%d\n", Now() - start,
		menus, picked, strlen(plan), gEnded, failed);
	return failed ? 1 : 0;
}

int main(int argc, char** argv)
{
	AppleHostConfig_t cfg;
	const char* secs = Opt(argc, argv, "--seconds");
	const char* script = Opt(argc, argv, "--script");
	const char* shot = Opt(argc, argv, "--shot");
	double deadline, waitUntil = 0;
	if(argc < 2)
	{
		fprintf(stderr, "usage: %s GAME_DIR [--seconds=N] [--script=...] [--shot=FILE] [--overlay=DIR] [--font=FILE]"
		                " [--save=DIR] [--chinese|--sjis] [--args=...]\n", argv[0]);
		return 2;
	}
	if(Opt(argc, argv, "--movie"))
	{
		const char* sz = Opt(argc, argv, "--size");
		if(sz && sscanf(sz, "%dx%d", &gMovieW, &gMovieH) != 2)
			fprintf(stderr, "hosttest: bad --size (expected WxH)\n");
		return MovieTest(Opt(argc, argv, "--movie"), secs ? atof(secs) : 5);
	}
	memset(&cfg, 0, sizeof cfg);
	cfg.gameDir = argv[1];
	cfg.overlayDir = Opt(argc, argv, "--overlay");
	cfg.fontFile = Opt(argc, argv, "--font");
	cfg.saveDir = Opt(argc, argv, "--save");
	cfg.chinese = Opt(argc, argv, "--chinese") != NULL;
	// the text encoding: detected from the game's scripts unless a test forces it
	cfg.scriptEncoding = Opt(argc, argv, "--chinese")    ? APPLE_HOST_ENCODING_GBK
						 : Opt(argc, argv, "--sjis") ? APPLE_HOST_ENCODING_SJIS
													 : APPLE_HOST_ENCODING_AUTO;
	cfg.engineArgs = Opt(argc, argv, "--args");
	AppleHost_SetEndHandler(OnEnd);
	AppleHost_SetMessageBoxHandler(OnMessageBox);
	if(!AppleHost_Start(&cfg))
	{
		fprintf(stderr, "hosttest: the engine did not start\n");
		return 1;
	}
	deadline = Now() + (secs ? atof(secs) : 30);
	if(Opt(argc, argv, "--autoplay"))
		return AutoPlay(Opt(argc, argv, "--autoplay"), Opt(argc, argv, "--autoplay-dir"), deadline);
	while(Now() < deadline && gEnded == -1000)
	{
		if(script && *script && Now() >= waitUntil)
		{
			char word[64], arg[512];
			int n = 0, x, y;
			while(*script == ' ')
				script++;
			if(sscanf(script, "%63s%n", word, &n) == 1)
			{
				script += n;
				if(!strcmp(word, "wait") && sscanf(script, "%d%n", &x, &n) == 1)
					waitUntil = Now() + x, script += n;
				else if((!strcmp(word, "click") || !strcmp(word, "rclick")) && sscanf(script, "%d %d%n", &x, &y, &n) == 2)
				{
					int b = word[0] == 'r';
					AppleHost_PointerMove(x, y);
					AppleHost_PointerButton(b, 1, x, y);
					usleep(60000);
					AppleHost_PointerButton(b, 0, x, y);
					waitUntil = Now() + 0.1;
					script += n;
				}
				else if(!strcmp(word, "move") && sscanf(script, "%d %d%n", &x, &y, &n) == 2)
					AppleHost_PointerMove(x, y), script += n;
				else if(!strcmp(word, "key") && sscanf(script, "%i%n", &x, &n) == 1)
				{
					AppleHost_Key(x, 1);
					usleep(60000);
					AppleHost_Key(x, 0);
					script += n;
				}
				else if((!strcmp(word, "keydown") || !strcmp(word, "keyup")) && sscanf(script, "%i%n", &x, &n) == 1)
					AppleHost_Key(x, word[3] == 'd'), script += n;
				else if(!strcmp(word, "wheel") && sscanf(script, "%d%n", &x, &n) == 1)
					AppleHost_Wheel(x), script += n;
				else if(!strcmp(word, "shot") && sscanf(script, "%511s%n", arg, &n) == 1)
					WriteShot(arg), script += n;
				else
				{
					fprintf(stderr, "hosttest: bad script word \"%s\"\n", word);
					script = NULL;
				}
			}
		}
		usleep(10000);
	}
	if(shot)
		WriteShot(shot);
	if(gEnded != -1000)
		fprintf(stderr, "hosttest: the engine ended (%d)\n", gEnded);
	else
		fprintf(stderr, "hosttest: time is up\n");
	return 0;
}
