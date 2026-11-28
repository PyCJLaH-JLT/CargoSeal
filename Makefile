IMAGE ?= cargoseal-build:lab2
.PHONY: build test
build:
	docker run --rm -v "$(CURDIR):/workspace" -w /workspace $(IMAGE) make -C firmware -j4
test:
	$(MAKE) -C tests test
	docker run --rm -v "$(CURDIR):/workspace" -w /workspace/tests/ao $(IMAGE) sh run.sh
