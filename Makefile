# Convenience entry point for the Yumnei source tree.
.PHONY: all clean run install-image run-iso run-disk-image x86_64-smoke x86_64-run rootfs test-ypt

all:
	$(MAKE) -C Yumnei all

clean:
	$(MAKE) -C Yumnei clean

run:
	$(MAKE) -C Yumnei run

install-image:
	$(MAKE) -C Yumnei install-image

run-iso:
	$(MAKE) -C Yumnei run-iso

run-disk-image:
	$(MAKE) -C Yumnei run-disk-image

x86_64-smoke:
	$(MAKE) -C Yumnei x86_64-smoke

x86_64-run:
	$(MAKE) -C Yumnei x86_64-run

rootfs:
	$(MAKE) -C Yumnei rootfs

test-ypt:
	$(MAKE) -C Yumnei test-ypt
