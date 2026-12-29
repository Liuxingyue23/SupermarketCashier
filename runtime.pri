# Keep the executable and its resources together in shadow builds.
CONFIG -= debug_and_release app_bundle
DESTDIR = $$OUT_PWD
assetRoot = $$PWD/resources
assets.target = deploy_assets
!mkpath($$DESTDIR/data): error(Cannot create data directory)
!mkpath($$DESTDIR/images/products): error(Cannot create images directory)
assets.commands = $(COPY_FILE) $$shell_quote($$shell_path($$assetRoot/data/default_goods.db)) $$shell_quote($$shell_path($$DESTDIR/data/default_goods.db))
exists($$assetRoot/images/products/*.png): assets.commands += $$escape_expand(\n\t) $(COPY_FILE) $$shell_quote($$shell_path($$assetRoot/images/products))$$shell_path(/*).png $$shell_quote($$shell_path($$DESTDIR/images/products/))
QMAKE_EXTRA_TARGETS += assets
PRE_TARGETDEPS += deploy_assets
