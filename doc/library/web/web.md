# Web Tools (for use with Emscripten)

## D3 Data Visualization Tools

```{toctree}
d3/d3
```

## API

<!-- API TOC -->
<!-- The above comment tells the API generator that this file has API docs. Don't remove it. -->
```{eval-rst}
.. toctree::
   :glob:

   api/*
```


## Owned interaction controllers

`emp/web/Fullscreen.hpp` supplies `web::Fullscreen`. Supply a panel ID, optional
content ID/aspect ratio, and change/fit callbacks. `Enter`, `Exit`, `Toggle`, and
`IsActive` control the panel. Native fullscreen uses a viewport fallback when
unavailable or rejected. `Refresh` rebinds after DOM replacement; `SetAspectRatio`
updates fitting. Destruction restores styles and releases observers, listeners,
and deferred work, including when a fullscreen request is still pending.

`emp/web/DragDrop.hpp` supplies `web::DragDrop` for source/target CSS selectors.
Matching elements need stable IDs. A payload factory runs at pointer-down, and
an eligibility callback selects targets. Drop callbacks receive source ID, target
ID, captured payload, and client coordinates. Thresholds and highlight classes
are configurable. `Cancel`, pointer cancellation, window blur, and destruction
clean up gestures; completed drops suppress their synthetic navigation click.
Controllers should be destroyed before the callback owners they capture.

`Color::GetRGBChannels` reads `#RGB`/`#RRGGBB` without a browser.
`CategoricalColorMap` cycles through caller-supplied colors; `ContinuousColorMap`
interpolates hex RGB stops, clamps its domain, and supports a missing-value color.
These color utilities also compile in native programs.

Run `make -C tests/web test-browser-interactions` for Chrome lifecycle regressions.
The test target uses the existing Emscripten, Karma, and Chrome dependencies.
