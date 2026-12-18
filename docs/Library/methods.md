---
title: Built-in methods
description: The methods shipped with the library, their exact rules and their parameters.
sidebar:
  order: 4
---

The library ships some reference methods per step. Together they give a
complete, checkable solution on the real data, serve as the baseline other
methods are compared with, and show how a method is written. The owners of
the schedule, routing and improvement roles take them over: tune them,
replace them, or add better methods next to them.

All of them are deterministic: the same inputs and parameters give the same
result. Ties are broken by the smaller node index or `seed`.

To list the methods of a step and their parameters at run time, including
those registered by other people:

```python
for method in tlor.methods("route"):
    print(method.name, "-", method.description)
    for p in method.params:
        print("   ", p.name, p.type, "default", p.default, "min", p.min, "max", p.max, "-", p.description)
```

The `TLOR` program has no listing option; the tables below are the reference.

## 1. `threshold` (schedule)

Collects each point when its predicted level reaches a fill threshold.

| Parameter | Type | Default | Bounds | Meaning |
| --- | --- | --- | --- | --- |
| `threshold` | double | `0.85` | `(0, 1]` | Fill rate at which a point is due. |
| `use_point_threshold` | bool | `true` | | Use the instance's `threshold` attribute for the points where it is set (from `point_policy.csv`), instead of the parameter. |

For each active point, the method walks the horizon day by day from the
start state, adding the predicted demand:

1. The point is **due** on the first day `t` where its level, that day's
   waste included, reaches `threshold × capacity_kg`, or where
   `t − last_collection` reaches its `max_days` attribute when that is set.
2. It is collected on the **latest day up to `t`**, after its previous
   collection, when at least one truck works; when there is none, on the
   **first working day after `t`** within the horizon. When no working day is
   left, it is not collected in this horizon.
3. Its level resets to zero after the collection, and the walk continues to
   the end of the horizon, so a point can be collected several times.

It neither balances days nor checks the fleet's capacity: on a busy day it
plans more than the trucks can carry, and `check` says so.

Report counter: `collections` (number of collections planned), in the phase
`due_days`.

## 2. `nearest_neighbour` (route)

Builds routes greedily, always driving to the nearest point that still fits.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `criterion` | string | `distance` | `distance` or `duration`: what "nearest" means. |

1. The trucks available that day are taken in index order. Each route starts
   at the depot and repeatedly goes to the nearest unvisited point, measured
   **from the current node** (the matrices are asymmetric), among those whose
   load fits in the truck's remaining capacity and whose visit still lets the
   truck get back to the depot and unload within its `max_work_s` for the
   day. When none fits, the route returns to the depot.
2. The same truck starts a new route while it can still serve a remaining
   point within its time; then the next truck takes over.
3. When every available truck is used up and points remain (or when no truck
   works that day), routes are still built, each given to the truck with the
   least work so far, ignoring the time limit. The result is complete but
   breaks constraints, and `check` reports `work_time`, `capacity` or
   `truck_unavailable`.

The time limit always uses durations, whatever the criterion.

Report counter: `candidates_evaluated` (points examined while choosing the
next one), in the phase `construction`.

## 3. `greedy` (route)

The first routing heuristic of the project, written to get an upper bound on
the distance of a day: a nearest-neighbour tour built for a single truck,
with its capacity as the only limit. It has no parameter.

1. Every tour is driven by the **first truck available** that day (truck 0
   when none is), and filled up to that truck's capacity.
2. From the depot, the truck repeatedly goes to the nearest unvisited point,
   by distance from the current node (ties to the smaller index), among those
   whose load still fits. When none fits, it returns to the depot and starts
   a new tour.
3. A point heavier than the truck on its own gets a tour of its own.

Unlike `nearest_neighbour`, it ignores the work time and the other trucks:
on a busy day, its tours exceed the truck's `max_work_s`, and `check` reports
`work_time`. When the work time of that first truck never binds, and no
point is heavier than the truck, `nearest_neighbour` builds the same tours:
both give the 934.4 km below.

Report phase: `construction`.

The `greedy_bound` program, built with every preset, runs it on all active
points with every container full and one 10 t truck, and prints the number of
tours and their distance: 14 tours and 934.4 km on the project data. It
finds `data/` and `Maps/` from any directory inside the repository:

```bash frame="terminal"
./build/linux-release/bin/greedy_bound
```

## 4. `shift_day` (improve)

Local search that moves one collection of one point to a nearby day when this
lowers the objective.

| Parameter | Type | Default | Bounds | Meaning |
| --- | --- | --- | --- | --- |
| `max_iterations` | int | `1000` | `≥ 0` | Maximum number of moves evaluated. |
| `max_shift` | int | `1` | `≥ 1` | Largest shift of a collection, in days. |
| `seed` | int | `0` | `≥ 0` | Seed of the order in which moves are tried. |

1. Days of the solution that are planned but not routed are routed first,
   with the route method given to `improve`.
2. A **move** takes one collection of one point and shifts it by at most
   `max_shift` days, within the plan's days, onto a day with at least one
   truck available and where that point is not already collected.
3. The moves are tried in an order shuffled with the seed. For each move, the
   loads are recomputed with `simulate` on the predicted demand, every day
   whose points or loads changed is routed again, and the objective is
   computed with the weights.
4. The first move that **strictly lowers** the objective is kept, and a new
   pass starts. The search stops after a pass without improvement, or after
   `max_iterations` evaluated moves.

:::caution[It needs weights]
With no weights the objective is always 0, so no move is ever kept and the
solution comes back unchanged. Pass at least one weight, such as
`{"distance_m": 1, "overflow_point_days": 1e6}`.
:::

Each move routes the changed days again, so the method is slow with a route
method written in Python. On the real data, day by day over 63 days with
`nearest_neighbour` and a release build, one run took about 14 s with the
default parameters (2 s week by week), against 0.01 s without improvement.

Report phases and counters: `initial_routing`, then `search` with
`moves_evaluated` and `moves_accepted`; the routing calls appear inside as
`call:route/<method>`.

## 5. `insert_nearby` (improve)

Adds to the existing routes the points that are not collected that day but
lie close to them, as long as no constraint breaks.

| Parameter | Type | Default | Bounds | Meaning |
| --- | --- | --- | --- | --- |
| `max_detour_m` | double | `500` | `≥ 0` | Largest extra distance an added point may cost its route, in metres. |
| `min_fill` | double | `0.5` | `[0, 1]` | Predicted fill rate a point must reach that day to be added. |

1. Days of the solution that are planned but not routed are routed first,
   with the route method given to `improve`.
2. The days are then taken in order. The levels come from `simulate` on the
   predicted demand, with the points already added on earlier days.
3. The **candidates** of a day are the active points whose level reaches
   `min_fill × capacity_kg`, leaving out those already collected or visited
   that day and those already past their `max_days` attribute. A candidate
   can go between any two consecutive nodes of a route; its **detour** is
   `distance(a, p) + distance(p, b) − distance(a, b)`, in the direction of
   the route.
4. An insertion is allowed when its detour is at most `max_detour_m`, the
   route's load stays within the truck's `capacity_kg`, and the truck's work
   over all its routes of the day stays within `max_work_s`. Routes whose
   truck is unavailable that day, or whose truck has a route that does not
   start and end at the depot or visits an unplanned node, are left alone.
5. The allowed insertion with the smallest detour is made (ties to the
   smaller node index), the point is added to the plan that day, and the
   search starts again on the same day until no insertion is allowed.

An added collection empties the point earlier, so its later collections
carry less and no route of a later day can become too heavy: the method adds
no violation, and `check` on the predicted demand finds none it did not find
before. A point past its `max_days` is left out because collecting it in the
middle of its delay would start a second one. It does not use the weights and never re-routes a day it has
changed; the routes keep their order and only grow.

The point's later collections in the plan stay where they are. With
`run_rolling`, the days after the kept ones are planned again, so an added
collection pushes the next one back; on a plan used as it is, the later
collection of an added point is made with less waste in the container.

On the real data, day by day over 63 days with `threshold` (0.85),
`nearest_neighbour`, 6 trucks of 8 t and 8 h, weekends off, and a release
build:

| Improve | Distance | Routes | Collections | Low-fill collections | Violations | Time |
| --- | --- | --- | --- | --- | --- | --- |
| none | 5,722 km | 79 | 1,099 | 18 | 0 | 0.004 s |
| `insert_nearby` | 4,901 km | 63 | 1,320 | 10 | 0 | 0.11 s |
| `insert_nearby`, `max_detour_m=1000` | 4,842 km | 60 | 1,282 | 11 | 0 | 0.12 s |
| `insert_nearby`, `min_fill=0.3` | 4,698 km | 59 | 1,430 | 434 | 0 | 0.23 s |

Report phases and counter: `initial_routing`, then `insertion` with
`points_added`.

## 6. `frequency` (schedule)

Builds a pattern of `horizon` days in which every point has fixed collection
days, for the [periodic driver](../steps/#4-the-periodic-driver), which
repeats it up to the request's `repeat_until`. Its cost is a first upper
bound for repeated plans: it sizes each point on its worst window of demand
and ignores where the points are.

| Parameter | Type | Default | Bounds | Meaning |
| --- | --- | --- | --- | --- |
| `threshold` | double | `0.85` | `(0, 1]` | Fill rate a point must not exceed. |
| `use_point_threshold` | bool | `true` | | Use the instance's `threshold` attribute for the points where it is set, instead of the parameter. |

With `s` the start day, `P` the horizon and `u` the request's
`repeat_until`:

1. The **working days** are the days of `[s, s + P)` with at least one truck.
   Gaps are counted around the pattern: a point collected on day `a`, then
   next on day `b`, gathers the demand of `b − a` days; after the last visit
   of the pattern comes the first visit of the next repetition.
2. A point's **longest gap** `g` is the largest number of days such that
   every window of `g` consecutive days of `[s, u]` holds at most
   `threshold × capacity_kg` of predicted demand. When the point's
   `max_days` attribute is set, `g` is at most its integer part.
3. For each working day as a first visit, the method jumps each time to the
   **latest working day at most `g` days ahead**, until the gap back to the
   first visit of the next repetition is at most `g`. Every point is visited
   at least once per pattern.
4. The **start state** decides how long the first visit can wait: from the
   point's `level_kg`, adding the predicted demand day by day, the first
   visit must come before the level passes `threshold × capacity_kg`, and,
   when `max_days` is set, at most `max_days` days after its
   `last_collection`. Among the visit sets whose first visit is in time, the
   method keeps those with the fewest visits; when none is in time (a point
   already over its limit on the first day), those whose first visit is the
   earliest.
5. A point for which no first visit works (one day of demand already above
   its limit, or a gap that the days off make too long, such as Friday to
   Monday) is **unservable**: it is collected on every working day.
6. Points are taken by **decreasing mean daily demand** over `[s, u]`. Each
   visit adds to its day the point's mean daily demand times the gap before
   it. Among its visit sets, a point takes the one whose most loaded visited
   day, after adding, is the lightest; then the one with the lighter total on
   its visited days; then the one with the earliest first visit.

The gaps aim at the steady state, and the start state only chooses where
each point's visits fall in the pattern, so the first repetition does not
overflow. It ignores the fleet's capacity, so a pattern day can be more than
the trucks can do. Called outside the periodic driver it still returns a
pattern that visits every point: in a rolling run, whose last windows shrink
to a few days, the last days then collect nearly every point.

Report phases and counters: `gaps` with `unservable_points`, then `assign`
with `collections`.

## 7. `weekly_proximity` (schedule)

Alex's weekly pattern, solved with CP-SAT (OR-Tools). It plans one week in
which every point has fixed collection days, on the days the fleet works,
and repeats it over the horizon. Unlike `frequency`, it looks at where the
points are: it puts points close to each other on the same day.

| Parameter | Type | Default | Bounds | Meaning |
| --- | --- | --- | --- | --- |
| `threshold` | double | `0.85` | `(0, 1]` | Fill rate a point must not exceed. |
| `use_point_threshold` | bool | `true` | | Use the instance's `threshold` attribute for the points where it is set, instead of the parameter. |
| `reproducibility` | bool | `true` | | When true, the same inputs and seed give the same week; when false, CP-SAT runs on the clock and may give different weeks. |
| `time_limit_s` | double | `30` | `> 0` | Time CP-SAT may search, in seconds of deterministic time when `reproducibility` is true, or of wall-clock time when false. |
| `seed` | int | `0` | `[0, 2³¹ − 1]` | Seed of CP-SAT's random choices. |

From the command line: `--param schedule.time_limit_s=60 --param schedule.seed=7`.

### 7.1 The model

The class `weekPolicy` takes a distance matrix `D` between the points; for
each point, `dur_max`, the largest number of days in a row it may go without
a visit; the number of working days of the week, 5 or 7; the time limit; and
the seed. It builds one CP-SAT model:

1. A boolean `x[d][p]` for each day `d` of the week (0 is Monday) and each
   point `p`, true when `p` is collected that day. With 5 working days,
   Saturday and Sunday are fixed to false.
2. **Service**: every window of `dur_max[p] + 1` consecutive days, counted
   around the week (Sunday is followed by Monday), holds at least one visit
   of `p`.
3. **Objective**, three levels, each weighted so that it always outweighs
   all the levels below it:
   1. the fewest visits in the week;
   2. then the fewest points on the busiest day (a number of points, not of
      kilograms);
   3. then the smallest sum of `D[a][b]` over the pairs of points `a < b`
      collected on the same day. A boolean `y` per pair and day is forced to
      1 when both points are collected that day.
4. CP-SAT searches with the seed, in **interleaved** mode: its parallel
   search runs in fixed batches of tasks, so the result does not depend on
   which thread finishes first. It stops after `time_limit_s` of
   **deterministic time**, a count of the work done rather than a reading of
   the clock, and keeps the best week found. When it finds none, the method
   fails with `infeasible`.

### 7.2 Limits

It ignores the start state, like `frequency`, and the fleet's capacity and
work time: it balances the number of points per day, not their weight.

It can be reproducible: the same inputs and seed give the same plan, whatever
the load of the machine. Another seed gives another week, with the same
number of visits. OR-Tools states that the interleaved search does not
depend on the number of threads; whether two operating systems give the
same week has not been checked.

The deterministic time is only close to seconds: on the real data, a limit
of 10 took 15 s and a limit of 30 took 37 s with weekends off, 56 s with a
truck every day. This suits the periodic driver; a rolling run plans again
at every step, which takes about 40 minutes over 63 days with `step` 1 and
the default limit.

## 8. `weekly_balanced` (schedule)

Alex's second weekly pattern. It plans and repeats one week like
[`weekly_proximity`](#7-weekly_proximity-schedule), with the same
parameters, but ignores where the points are: it evens out the number of
points per day, and solves in seconds.

### 8.1 The model

The class `weekPolicy2` takes `dur_max`, the number of working days, the
time limit and the seed, but no distance matrix. Its variables and its
service constraint are those of `weekly_proximity` (items 1 and 2 of 7.1).
Its objective has two levels, the first always outweighing the second:

1. the fewest points on the busiest day;
2. then the fewest visits in the week.

CP-SAT searches as in item 4 of 7.1. Without the pairs `y`, the model is
small enough for CP-SAT to prove its week optimal well before
`time_limit_s` on the real data.

### 8.2 Limits

It has the limits of `weekly_proximity`: it ignores the start state and the
fleet's capacity and work time. Equal numbers of points per day do not make
equal work: the length of each day's routes still depends on where its
points are.

## 9. `weekly_clustered` (schedule)

It plans and repeats one week like
[`weekly_proximity`](#7-weekly_proximity-schedule), with the same
parameters, but sees where the points are only through their clusters: it
puts as few clusters as it can on each day, and solves in seconds.

It needs the `cluster_id` attribute, a positive integer, on every active
point; the loader reads it from the `cluster_id` column of
`active_points.csv`. Without it, the method fails with `invalid_argument`.

### 9.1 The model

The class `weekPolicy3` takes `dur_max`, the cluster of each point, the
number of working days, the time limit and the seed. Its variables and its
service constraint are those of `weekly_proximity` (items 1 and 2 of 7.1).
A boolean per day and cluster is true when at least one point of the cluster
is collected that day. Its objective has two levels, the first always
outweighing the second:

1. the fewest clusters on the busiest day;
2. then the fewest visits in the week.

CP-SAT searches as in item 4 of 7.1.

### 9.2 Limits

It has the limits of `weekly_proximity`: it ignores the start state and the
fleet's capacity and work time. It does not balance the points either: a day
with few clusters can still hold many points.

## 10. `clarke_wright` (route)

Sahiya's savings heuristic (Clarke and Wright), in its directed form, since the
distances are asymmetric. It has no parameter.

1. Every point starts on a route of its own: depot, point, depot.
2. For every ordered pair of points `(i, j)`, the saving of driving from `i`
   to `j` instead of through the depot is
   `d(i, depot) + d(depot, j) − d(i, j)`. The positive savings are sorted
   from the largest, ties to the smaller `i`, then the smaller `j`.
3. For each saving in that order, the route that ends with `i` and the route
   that starts with `j`, when they are two different routes, are joined:
   the first, then the second. A route is never reversed. The join is kept
   when one of the trucks can drive it alone: its load within the truck's
   capacity and its duration (driving, service at each point and unloading
   at the depot) within the truck's `max_work_s`.
4. The routes go, from the longest to the shortest, to the trucks available
   that day (every truck when none is), each to the one that will then have
   worked the least among those that can still take it. A route no truck can
   take goes to the one that has worked the least, and `check` reports
   `work_time`.

## 11. Choosing parameters

Parameters are checked before the method runs: an unknown name, a wrong type
or a value out of bounds fails with `invalid_param`, and the message names
the parameter and the method. In Python, pass them as a dict:

```python
plan = tlor.schedule(inst, fleet, None, 0, 7, "threshold",
                     params={"threshold": 0.9, "use_point_threshold": False})
```

From the command line, use `--param schedule.threshold=0.9`. To write your
own method, see [Python package](../python/#8-writing-a-method-in-python) or
[C++](../cpp/#3-adding-a-built-in-method).
