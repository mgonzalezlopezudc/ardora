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
	INET_ROOT="$(INET_ROOT)" uv run --python '>=3.12' --with-requirements doc/requirements.txt python doc/build.py

publish-docs:
	bash doc/publish.sh
