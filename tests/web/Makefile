# @MAM 04-18-2024
# turned off as part of dejquerification, manually verified still working
# these tests should get fixed and reactivated at some point
# TODO ConfigPanel Card Modal ToggleSwitch CodeBlock FontAwesomeIcon ClickCounterDemo ClickCollapseDemo ValueBox ReadoutPanel  
TEST_NAMES =  Collapse LoadingModal CommentBox LoadingIcon Element TextFeed Widget js_utils JSWrap

# Flags to use regardless of compiler
CFLAGS_all := -Wall -Wno-unused-function -Wno-gnu-zero-variadic-macro-arguments -Wno-dollar-in-identifier-extension -std=c++23 -g -I../../include/ -I../../

# Emscripten compiler information
CXX_web := emcc
OFLAGS_web := -Werror -pedantic -Wno-dollar-in-identifier-extension -s TOTAL_MEMORY=67108864

#A bug in llvm compilers causes them to erroneously warn about braces around
#initializer lists - to compile files with them, we need to remove -Werror
OFLAGS_web_braces := -pedantic -Wno-dollar-in-identifier-extension -s TOTAL_MEMORY=67108864

CFLAGS_web := $(CFLAGS_all) $(OFLAGS_web_braces) --js-library ../../include/emp/web/library_emp.js --js-library ../../include/emp/web/d3/library_d3.js -s EXPORTED_FUNCTIONS="['_main', '_empCppCallback', "_malloc"]" -s DISABLE_EXCEPTION_CATCHING=1 -s NO_EXIT_RUNTIME=1 -s EXPORTED_RUNTIME_METHODS='["ccall", "cwrap", "stringToUTF8"]' -s WASM=0

test: $(addprefix test-, $(TEST_NAMES)) test-RawImage

# Run this regression in a browser: compilation alone can accept invalid EM_ASM JavaScript.
.PHONY: test-RawImage
test-RawImage:
	$(CXX_web) $(CFLAGS_all) -fno-exceptions -g0 RawImage.cpp --js-library ../../include/emp/web/library_emp.js -sEXPORTED_FUNCTIONS=_main,_empCppCallback,_malloc,_free -sEXPORTED_RUNTIME_METHODS=ccall,cwrap,stringToUTF8 -sNO_EXIT_RUNTIME=1 -sWASM=1 -sSINGLE_FILE=1 -sWASM_ASYNC_COMPILATION=0 -o test-RawImage.js
	node --check test-RawImage.js
	../../third-party/node_modules/.bin/karma start karma-rawimage.conf.js

test-%: %.cpp
	$(CXX_web) $(CFLAGS_web) $< -o $@.js
#  cp ../../third-party/package.json .
#  npm install
#  ../../third-party/node_modules/karma/bin/karma start karma.conf.js --filename $@

test-GetUrlParams: GetUrlParams.cpp
	source ../../third-party/emsdk/emsdk_env.sh; \
	$(CXX_web) $(CFLAGS_web) $< -o $@.js
	node $@.js

../../third-party/Catch/single_include/catch2/catch.hpp:
	git submodule init
	git submodule update

coverage: CFLAGS_all := -std=c++23 -pthread -g -Wall -Wno-unused-function -I../../coverage_source/ -I../../ -I../../third-party/cereal/include/ -DEMP_TRACK_MEM -Wnon-virtual-dtor -Wcast-align -Woverloaded-virtual -ftemplate-backtrace-limit=0 -fprofile-instr-generate -fcoverage-mapping -fno-inline -fno-elide-constructors -O0
coverage: $(addprefix cov-, $(NATIVE_TEST_NAMES))

# Test in debug mode with pointer tracking
fulldebug: CFLAGS_all := -std=c++23 -pthread -g -Wall -Wno-unused-function -I../../include/ -I../../third-party/cereal/include/ -I../../ -pedantic -DEMP_TRACK_MEM -Wnon-virtual-dtor -Wcast-align -Woverloaded-virtual -ftemplate-backtrace-limit=0 # -Wmisleading-indentation
fulldebug: $(addprefix test-native-, $(NATIVE_TEST_NAMES))
	rm -rf test*.out

# Test optimized version without debug features
opt: FLAGS := -std=c++23 -pthread -DNDEBUG -O3 -Wno-unused-function -I../../include/ -I../../third-party/cereal/include/ -I../../ -DCATCH_CONFIG_MAIN
opt: $(addprefix test-native-, $(NATIVE_TEST_NAMES))
	rm -rf test*.out

cranky: FLAGS := -std=c++23 -pthread -g -Wall -Wno-unused-function -I../../include/ -I../../third-party/cereal/include/ -I../../ -pedantic -DEMP_TRACK_MEM -Wnon-virtual-dtor -Wcast-align -Woverloaded-virtual -Wconversion -Weffc++ -DCATCH_CONFIG_MAIN
cranky: $(addprefix test-native-, $(NATIVE_TEST_NAMES))
	rm -rf test*.out

clean:
	rm -f *.js.map *.js.mem *~ color_map.out
	ls *.js | grep -v 'karma.*conf.js' | xargs rm || true

# Debugging information
print-%: ; @echo '$(subst ','\'',$*=$($*))'

# Offline DOM regressions. Uses the existing Karma/Chrome dependencies in tests/web/node_modules.
.PHONY: test-browser-reusable
test-browser-reusable:
	$(CXX_web) $(CFLAGS_all) -fno-exceptions -O1 -g0 ReusableControls.cpp --js-library ../../include/emp/web/library_emp.js -sEXPORTED_FUNCTIONS=_main,_empCppCallback,_malloc,_free -sEXPORTED_RUNTIME_METHODS=ccall,cwrap,stringToUTF8 -sNO_EXIT_RUNTIME=1 -sWASM=1 -sSINGLE_FILE=1 -sWASM_ASYNC_COMPILATION=0 -o test-ReusableControls.js
	./node_modules/.bin/karma start karma-reusable.conf.js

.PHONY: test-native-helpers-web
test-native-helpers-web:
	$(CXX_web) $(CFLAGS_all) -fno-exceptions NativeHelpers.cpp -sENVIRONMENT=node -sEXIT_RUNTIME=1 -o test-NativeHelpers.js
	node test-NativeHelpers.js

# Fullscreen fallback/native lifecycle and pointer gesture regressions.
.PHONY: test-browser-interactions
test-browser-interactions:
	$(CXX_web) $(CFLAGS_all) -ffp-contract=off -fno-exceptions -O1 -g0 InteractionControllers.cpp --js-library ../../include/emp/web/library_emp.js -sEXPORTED_FUNCTIONS=_main,_empCppCallback,_malloc,_free -sEXPORTED_RUNTIME_METHODS=ccall,cwrap,stringToUTF8 -sNO_EXIT_RUNTIME=1 -sWASM=1 -sSINGLE_FILE=1 -sWASM_ASYNC_COMPILATION=0 -o test-InteractionControllers.js
	node --check test-InteractionControllers.js
	./node_modules/.bin/karma start karma-interactions.conf.cjs
