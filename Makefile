MODE ?= release
INET_ROOT ?= $(abspath ../inet)
OPTIONS = --deep --make-so -o ARDORA -O out -pARDORA -DINET_IMPORT -I. \
          -I"$(INET_ROOT)/src" -L"$(INET_ROOT)/src" '-lINET$$(D)' \
          -DINET_WITH_AIS -DINET_WITH_AISCOSIMULATION -DINET_WITH_VDES \
          -DINET_WITH_SYNTHETICACOUSTICRANGINGEXCHANGE \
          -DINET_WITH_BUNDLESECURITY -DINET_WITH_BUNDLETCPCLTLS -lssl -lcrypto

ifeq ($(shell grep -c '^\#define INET_WITH_VISUALIZATIONOSG' "$(INET_ROOT)/src/inet/features.h" 2>/dev/null),0)
OPTIONS += -X ardora/visualizer/osg
endif

.PHONY: all makefiles clean check
all: makefiles
	$(MAKE) -C src MODE=$(MODE)

makefiles:
	@test -f "$(INET_ROOT)/src/inet/features.h" || { echo "Set INET_ROOT to a built INET checkout"; exit 1; }
	cd src && opp_makemake -f $(OPTIONS)

clean:
	$(MAKE) -C src MODE=$(MODE) clean

check: all
	INET_ROOT="$(INET_ROOT)" python3 showcases/maritime/run_demo.py

.PHONY: docs publish-docs
docs:
	INET_ROOT="$(INET_ROOT)" uv run --python '>=3.13' --with-requirements doc/requirements.txt python doc/build.py

publish-docs:
	bash doc/publish.sh

.PHONY: check-project check-models check-manual check-standards
check-standards: check-project
	python3 doc/project/enforcement/check_standards.py

check-project:
	uv run --with 'markdown-it-py>=3,<5' python doc/project/enforcement/check_project.py
	uv run --with 'markdown-it-py>=3,<5' python -m unittest discover -s doc/project/enforcement
	python3 doc/project/enforcement/fixtures.py
	python3 -m unittest discover -s tests/validation

check-models:
	python3 doc/project/enforcement/models.py "$(INET_ROOT)"

check-manual:
	uv run --python '>=3.13' --with-requirements doc/requirements.txt python doc/build.py --check

.PHONY: validation
validation:
	INET_ROOT="$(INET_ROOT)" python3 tests/validation/validate.py --mode "$(MODE)" $(if $(OUTPUT),--output "$(OUTPUT)")
