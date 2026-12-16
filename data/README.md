# Role 1 — Data Tables and Column Guide

This package contains the CSV tables produced for Role 1, together with a bilingual, machine-readable data dictionary.

## Package contents

- `tables/`: the shareable CSV tables.
- `original/`: read-only source files supplied with the project.
- `documentation/`: one bilingual English/French column guide per table.
- `COLUMN_DICTIONARY_EN_FR.csv`: one row per table/column, with type, unit, English description, French description, and usage notes.
- `MANIFEST_SHA256.csv`: file checksums for integrity verification.

The tables can be regenerated from the repository root with:

```bash
python -m pip install -r scripts/requirements-role1.txt
python scripts/run_role1_analysis.py
```

## Tables

### `active_points.csv`

Canonical point register with location, observed capacity, source-presence flags, and the final active/inactive decision.

Recommended use: All roles. Filter active = True for modelling; point 328 is the depot and must not be treated as a collection point.

### `point_clusters.csv`

Geographic groups for active collection points based on road distances. Join to the daily schedule on point_id. Cluster IDs are shared across dates. The full register also includes `cluster_id` for inactive sites. See [the bilingual guide](documentation/point_clusters_EN_FR.md) for the 5 km rule.

### `actual_point_day.csv`

Historical collections aggregated to one row per point and collection date.

Recommended use: Validation and baseline analysis. Several source container rows on the same point-date are summed.

### `daily_demand.csv`

Standardized daily demand extracted from the provided linear forecast.

Recommended use: Demand simulation input. The forecast was supplied with the subject; it was not fitted by Role 1.

### `daily_policy_features.csv`

Daily predicted state under the selected point-specific collection threshold.

Recommended use: Main hand-off to routing/scheduling. Route all `mandatory_collection = True` points first, then rank optional candidates by descending `collection_priority`. `recommended_collection` remains a planning signal, not a final vehicle route.

The table also reports `estimated_days_to_fill_from_empty` and `recommended_collections_per_week` for each point and forecast date. The frequency is never below one collection per week; faster-filling points may require more visits.

The simulation no longer assumes that every container is empty on the first date. `initial_inventory_l` is back-cast from the first observed collection, and `inventory_l_end_of_day` gives the remaining volume after each daily collection decision.

### `inventory_boundaries.csv`

One row per active point with the estimated inventory at the start of the forecast and the simulated inventory at the end. Use this table when initializing or checking a routing horizon.

### `point_policy.csv`

Selected collection threshold for each active point and its performance in three demand scenarios.

Recommended use: Point-level policy hand-off. Use threshold as a proposed operating rule; routing may require coordinated collection days.

### `prediction_validation.csv`

Observed collection events matched with forecast volume accumulated since the previous observed collection.

Recommended use: Forecast diagnostics only; do not use directly as daily routing demand.

### `threshold_evaluation.csv`

Full audit table for every tested point-threshold combination across three demand scenarios.

Recommended use: Role 1/Role 4 sensitivity analysis and policy review. point_policy.csv contains the selected row per point.

## Shared conventions

- Dates use ISO format `YYYY-MM-DD`.
- CSV files use UTF-8, `;` as separator, and `.` as decimal mark.
- Volumes are in litres (`l`); masses are in kilograms (`kg`).
- `capacity_kg` is the canonical capacity field for optimization. It is converted with each point's own kg-per-litre ratio from the supplied forecast; litre fields are retained for traceability and fill-rate calculations.
- Fill rates and thresholds are fractions: `0.80` means 80%.
- Scenario suffixes `_80pct`, `_100pct`, and `_120pct` mean demand scaled to 80%, baseline 100%, and 120% respectively.
- Blank/`NaN` mean-fill values indicate that no collection occurred in that scenario.
- The modelling set has 300 active collection points. This is derived from the current files, not imposed as a subject requirement.
- Initial simulated inventory is assumed to be zero on 2023-04-14.
- The supplied linear forecast is treated as fixed daily demand per point; Role 1 did not train this forecast.
- Collection recommendations do not account for road distances, truck capacity, route duration, or daily fleet limits. Those constraints belong to the routing/optimization stage.
- `collection_priority` is a normalized operational score: 40% fill urgency, 35% seven-day overflow risk, 15% waiting time normalized at 14 days, and 10% expected daily volume relative to capacity.
- Every active point must be collected at least once in every rolling seven-day window. On the seventh day without service, both `mandatory_collection` and `recommended_collection` become true even if the fill threshold has not been reached.
- `mandatory_collection` is true when the weekly service deadline is reached, the point is full/overflowing, or capacity is expected to be reached no later than the next day. It is intentionally stricter than `recommended_collection`; routing must handle mandatory points before optimizing optional visits.

## Important interpretation

`overflow_events_*` is a conservative daily capacity-exceedance diagnostic, not proof that a physical overflow occurred. The exact within-day generation and collection time is unknown.

Use `daily_policy_features.csv` as the main interface with the routing team, `point_policy.csv` for the selected operating rule, and `threshold_evaluation.csv` when reviewing or changing that rule.
