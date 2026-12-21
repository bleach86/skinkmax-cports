/*
 * Run as the package is built: the card pictures scaled ahead to the
 * widths the layouts use at 640x480, with the games' own code, into the
 * files they keep scaled pictures in. Decoding and scaling them takes a
 * minute on Skink Max.
 *
 *   mkcards cards.zip directory width...
 *
 * Copyright (C) 2026 Skink Max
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


#include <cstdio>
#include <cstdlib>

#include "../sdl/cards.h"

// app.cpp's
static const float CARD_ASPECT = 726.0f / 500.0f;

int main(int argc, char **argv) {
  CardArt art;
  if (argc < 4 || !art.loadDeck(argv[1])) {
    fprintf(stderr, "usage: mkcards cards.zip directory width...\n");
    return 1;
  }
  for (int i = 3; i < argc; ++i) {
    int w = atoi(argv[i]);
    std::string file = std::string(argv[2]) + "/cards-" + std::to_string(w) + ".cache";
    remove(file.c_str());
    art.build(w, (int)(w * CARD_ASPECT + 0.5f), file);
    FILE *f = fopen(file.c_str(), "rb");
    if (!f) {
      fprintf(stderr, "mkcards: %s: not written\n", file.c_str());
      return 1;
    }
    fclose(f);
  }
  return 0;
}
