pkgname = "musl-safety-override"
pkgver = "1"
pkgrel = 0
build_style = "meta"
pkgdesc = "Skink Max's choice of musl-mallocng as its allocator"
license = "custom:meta"
url = "https://github.com/bleach86/skinkmax-cports"
# musl-mallocng depends on this name, so that it's only installed on
# purpose; Skink Max uses it on purpose (it's in the card's world). A real
# package here, not provided by base-skinkmax: the first cards' world pins
# a virtual package of this name (musl-safety-override=<date>), which any
# other package providing the name breaks, so apk upgrade would keep the
# old base-skinkmax. Those cards keep their virtual package
