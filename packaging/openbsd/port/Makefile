COMMENT =	floating music panel and searchable listening history
V =		0.3.0
DISTNAME =	prettypresenter-${V}
CATEGORIES =	audio
HOMEPAGE =	https://github.com/AlfredoLlaquet/prettypresenterapp
SITES =		${HOMEPAGE}/releases/download/v${V}/
EXTRACT_SUFX =	.tar.xz

# GNU General Public License, version 3
PERMIT_PACKAGE = Yes
MODULES =	devel/cmake x11/qt6
MODQT6_DEPS =	No
LIB_DEPENDS =	x11/qt6/qtbase
RUN_DEPENDS =	x11/dbus devel/desktop-file-utils x11/gtk+4,-guic
WANTLIB +=	${COMPILER_LIBCXX} Qt6Core Qt6DBus Qt6Gui Qt6Network Qt6Sql Qt6Widgets c m
CONFIGURE_ARGS = -DBUILD_TESTING=ON

.include <bsd.port.mk>
