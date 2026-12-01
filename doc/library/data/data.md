# Data Collection and Recording Tools

Empirical includes a variety of tools for gathering and recording data.
The core of these tools is the DataNode class. DataNodes are containers
that you can pass as much data as you like into. When DataNodes are
built, they can be given various modifiers (specified as template
arguments) which control how much information they will collect about
the data they are passed. For instance, the `data::Current` modifier
gives the DataNode the power to remember the last value it was passed,
whereas the `data::Stats` modifier keeps track of a variety of
statistics about the distribution of data that the node has been
passed. Except where otherwise noted, modifiers can be combined freely.
Some also have dependencies on simpler modifiers. On the whole,
DataNodes are designed to be as light-weight as possible while still
keeping track of the desired information.

DataNodes that accept the same type of data and have the same modifiers
can be grouped together using a DataManager.

The DataInterface class provides a general interface for interacting
with DataNodes of any type. This is useful in cases where you have a
collection of different types of DataNodes and want to operate on them
without casting.

The DataFile class provides an interface for recording data at regular
intervals. This data can come from DataNodes, the return of a specified
function, or the contents of a specified variable. DataFiles are useful
for collecting data over the course of a computational experiment.

## Data Tools API

<!-- API TOC -->
<!-- The above comment tells the API generator that this file has API docs. Don't remove it. -->
```{eval-rst}
.. toctree::
   :glob:

   api/*
```


## Recoverable CSV output and bounded history

`emp::DataOutput` supports `SetAppend(true)` with header verification, including
quoted or multiline column names. An empty destination receives one header.
`GetHeader()` and `GetColumnNames()` expose the schema. `TryOutput()`,
`TryPrintHeaders()`, and `TryOutputLine(stream)` report failures without aborting;
the original convenience output methods report failures through `notify::Error`.
`SetCreateDirectories` and `SetEnabled` control destination setup and suppression.
DataOutput owns its stream and is move-only. Configure columns before output starts.

`emp::StatsTracker` adds `AddFinite(value)`, serializable state, and an online
floating-point mean that can remain finite when the accumulated total overflows.
Ordinary `Add` continues to accept nonfinite values; filtering is explicit.
Existing `DataNode` range statistics remain available for composable data pipelines.

`emp::TimeSeries<Sample>` stores coordinate/sample entries up to a selected capacity.
`Record(coordinate, sample, force)` returns `expected<bool,string>`: false means
the sample was skipped, while an error reports decreasing coordinates or stride
overflow. Coordinates are nondecreasing unsigned ticks. Full histories retain
every second entry and double their sampling stride. Repeated recorded coordinates
replace their sample. Interval zero disables recording, including forced recording.
Serialization preserves the history and future sampling schedule.

`emp::PlotSVG` accepts `SVGPlotSeries` containing numeric points and optional ranges.
Options control linear/log axes, labels, dimensions, colors, legends, and ranges.
Nonfinite or nonpositive logarithmic samples create gaps. `emp::TreeSVG` accepts
arbitrary string IDs and parent links, rejecting cycles, duplicate IDs, and missing
parents. These exports require no JavaScript or browser runtime.
