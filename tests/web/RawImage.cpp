/**
 * This file is part of Empirical, https://github.com/devosoft/Empirical
 * Copyright (C) 2026 Michigan State University
 * MIT Software license; see doc/LICENSE.md
 *
 * @file tests/web/RawImage.cpp
 * @brief Browser regressions for RawImage loading, callbacks, and canvas drawing.
 */

#include "emp/web/Canvas.hpp"
#include "emp/web/Document.hpp"
#include "emp/web/JSWrap.hpp"
#include "emp/web/RawImage.hpp"

int main() {
  emp::Initialize();
  EM_ASM({
    const container = document.createElement('div');
    container.id = 'raw_image_test';
    document.body.appendChild(container);
  });

  // Keep the widgets, images, and callbacks alive while Mocha runs asynchronously.
  static emp::web::Document doc{"raw_image_test"};
  static emp::web::Canvas canvas{4, 4, "raw_image_canvas"};
  static emp::RawImage image{"/assets/raw-image.svg"};
  static emp::RawImage invalid{"data:image/png;base64,invalid"};
  static int loads = 0, errors = 0, unexpected_loads = 0, unexpected_errors = 0;
  image.OnLoad([] { ++loads; });
  image.OnError([] { ++unexpected_errors; });
  invalid.OnLoad([] { ++unexpected_loads; });
  invalid.OnError([] { ++errors; });
  doc << canvas;

  // Exercise drawing before the file finishes loading, as in an animation's first frame.
  canvas.Draw(image, {1, 1}, {2, 2});

  static emp::JSCallback loaded{[]() -> int {
    return image.HasLoaded() && !image.HasError() && loads == 1 && unexpected_errors == 0;
  }};
  static emp::JSCallback failed{[]() -> int {
    return invalid.HasError() && !invalid.HasLoaded() && errors == 1 && unexpected_loads == 0;
  }};
  static emp::JSCallback draw{[] {
    canvas.Clear();
    canvas.Draw(image, {0, 0}, {4, 4});
  }};

  EM_ASM({
    describe('RawImage', function() {
      const assert = chai.assert;
      const originalAlert = window.alert;
      // MarkError reports the expected invalid image through Alert before invoking OnError.
      window.alert = function() {};
      after(function() { window.alert = originalAlert; });

      function waitFor(callback, done, check) {
        const deadline = Date.now() + 3000;
        function poll() {
          try {
            if (emp.Callback(callback)) {
              if (check) check();
              done();
            } else if (Date.now() >= deadline) {
              done(new Error('Timed out waiting for the C++ image callback and load state'));
            } else {
              setTimeout(poll, 10);
            }
          } catch (error) { done(error); }
        }
        poll();
      }

      function pixel(x, y) {
        const ctx = document.getElementById('raw_image_canvas').getContext('2d');
        return Array.from(ctx.getImageData(x, y, 1, 1).data);
      }

      it('loads a file, invokes OnLoad, and draws it at the requested position and size', function(done) {
        waitFor($0, done, function() {
          assert.deepEqual(pixel(1, 1), [255, 0, 0, 255]);
          assert.deepEqual(pixel(2, 2), [255, 0, 0, 255]);
          assert.deepEqual(pixel(0, 0), [0, 0, 0, 0]);
          assert.deepEqual(pixel(3, 3), [0, 0, 0, 0]);
        });
      });

      it('draws an image that has already loaded', function(done) {
        waitFor($0, done, function() {
          emp.Callback($2);
          assert.deepEqual(pixel(0, 0), [255, 0, 0, 255]);
          assert.deepEqual(pixel(3, 3), [255, 0, 0, 255]);
        });
      });

      it('invokes OnError and records the error for an invalid image', function(done) {
        waitFor($1, done);
      });
    });
  }, loaded.GetID(), failed.GetID(), draw.GetID());
}
