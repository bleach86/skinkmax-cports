/* Chocolate Doom on Skink Max: what configure would find, by hand. No
   SDL: SDL2_mixer and SDL2_net are off, as configure's
   --disable-sdl2mixer and --disable-sdl2net turn them off. */

#define PACKAGE "chocolate-doom"
#define PACKAGE_NAME "Chocolate Doom"
#define PACKAGE_TARNAME "chocolate-doom"
#define PACKAGE_VERSION "3.1.1"
#define PACKAGE_STRING "Chocolate Doom 3.1.1"
#define PACKAGE_BUGREPORT "chocolate-doom-dev-list@chocolate-doom.org"
#define PACKAGE_URL ""
#define PROGRAM_PREFIX "chocolate-"
#define VERSION "3.1.1"

#define HAVE_DIRENT_H 1
#define HAVE_LINUX_KD_H 1
#define HAVE_MMAP 1
#define HAVE_DECL_STRCASECMP 1
#define HAVE_DECL_STRNCASECMP 1

#define DISABLE_SDL2MIXER 1
#define DISABLE_SDL2NET 1
