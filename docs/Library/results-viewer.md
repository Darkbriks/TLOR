---
title: Results viewer
description: Load report.json files and run directories in the browser, compare runs, and export figures and tables for a LaTeX report.
sidebar:
  order: 10
---

The [results viewer](/TLOR/results/) is a page of this site that reads the
files a run leaves behind and turns them into tables and figures. Your browser
reads the files itself: nothing is uploaded, and nothing is kept once the tab
is closed.

## 1. Loading runs

Drop files or directories on the page, or use **Pick files** or **Pick a
directory**. The quickest way is to drop the whole `local/runs/` directory:
the page walks it and finds every run inside. Each drop adds to what is
already loaded; **Clear** empties the page.

The page reads four kinds of files and ignores everything else (and skips
`node_modules/` and `.git/` directories):

| File | Recognised by |
| --- | --- |
| A [time report](../report/) | Any `.json` file whose content has `schema_version` and `calls`, whatever its name |
| `routes_<date>.json` | Its name |
| `route_statistics.csv`, `collection_schedule.csv` | Their names |

Only reports of schema version 1 are read. A file that cannot be read is
listed under the drop zone with the reason, and the rest still loads.

**Rows.** The page compares *rows*. Each call recorded in a report is one
row, so a `TLOR` run, whose report has one call, is one row. A directory with
solution files but no report is also a row, without the generation views.

**Solution files** (the routes and the two CSV files) belong to the directory
they are in. They are attached to a row only when there is no doubt: to the
only call of the report that has indicators, or to the directory's row when
it has no report. A directory with two reports, or a report with several
calls that have indicators, keeps its solution files unattached, and the page
says so.

**Names.** A row is named after the `experiment` key of the report's context
when there is one, else after its directory. A report with several calls adds
`#<index> <step>` to the name, and duplicates get `(2)`, `(3)`.

## 2. Comparing runs

The table lists every row. Its columns are:

- the method;
- the parameters whose value differs between rows, including the fleet
  (`fleet.capacity_kg`, …) and evaluation settings;
- the keys of the report's context that differ, except `command_line`;
- the wall time and the 15 [indicators](../concepts/#7-indicators-and-objective),
  in display units (km, h, t, %).

Parameters and keys that are the same in every row are listed once, above
the table. Click a header to sort; for indicators where lower is better, the
best value is in bold.

**Tick** up to eight rows to see them in detail. Each ticked row keeps its
colour in every figure until it is unticked.

Under the table, a scatter plot puts any two indicators against each other,
one dot per row, to show a trade-off. **Colour by** colours the unticked rows
by a parameter that varies, which makes a parameter sweep readable.

## 3. Generation: how each solution was produced

For the ticked rows:

- **Context**: library version, commit, build type, compiler, the command
  line. A report from a build other than `Release` is flagged: its times are
  not representative.
- **Parameters**, side by side, with the differences highlighted.
- **Phases**: the phase tree with counts, times, share of the parent phase
  and counters (click a phase to fold it), and the same tree as a figure. With
  two rows or more, a figure compares the time of the top-level phases.
  When one phase takes far more time than another (more than 20 times), the
  *Scale* selector, on *Auto* by default, switches both figures to a
  logarithmic scale so that the short phases stay readable; the labels keep
  the real times. Choose *Linear* for widths proportional to time.

## 4. Solution: what each solution is worth and looks like

- **Indicators**, as a table and as one small chart per indicator (choose
  which ones under *Indicators shown*).
- **Day by day**: distance, work time, load, routes, trucks, collections or
  mean fill, one line per row.
- **Fill rate at collection**: a histogram per row, with a line at the run's
  `evaluation.low_fill_threshold`.
- **Work per truck and day** for one row.
- **Routes on a map**, one day at a time: arrows give the direction, points
  collected that day are shaded by their fill rate, the depot is the black
  square. With two ticked rows, the two maps are side by side.

The figures of this section need the solution files. The page computes
nothing the library computes: it sums and counts what the files contain, so
container levels and overflow day by day are not shown.

## 5. Using a figure or a table in Overleaf

**Figures.** Choose PDF, set the width to the text width of your document,
and click **Export**. To find the text width, write `\the\textwidth` in the
document: it prints a length in points; divide by 28.45 for centimetres. The
figure is drawn at that width with 9 pt text, so include it at its natural
size, without `width=`, and its text keeps the size it was drawn with:

```latex
\begin{figure}
  \centering
  \includegraphics{indicators_baseline-vs-greedy.pdf}
  \caption{Indicators of the two runs.}
\end{figure}
```

Exports are always black on white, whatever the theme of the site. SVG is
also available (in LaTeX it needs the `svg` package and Inkscape), and PNG at
300 dpi.

**Tables.** **Copy LaTeX** puts a `tabular` on the clipboard; **Download
.tex** saves the same as a file. It needs `\usepackage{booktabs}` in the
preamble:

```latex
\begin{table}
  \centering
  \input{comparison.tex}
  \caption{Runs compared.}
\end{table}
```

**Download CSV** saves the raw values in the library's units (metres,
seconds, kilograms, fractions), for a script or a spreadsheet.
