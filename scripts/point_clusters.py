"""Group collection sites using the project's directed road-distance matrix."""
import json
from pathlib import Path

import numpy as np
import pandas as pd
from scipy.cluster.hierarchy import fcluster, linkage
from scipy.spatial.distance import squareform

MAX_DISTANCE_M = 5000
TEAM_COLUMNS = ["cluster_id", "point_id", "identifiant", "label", "commune", "latitude", "longitude"]


def cluster_points(points: pd.DataFrame, matrix_path: Path) -> pd.Series:
    with matrix_path.open() as source:
        roads = np.asarray(json.load(source), dtype=float)
    ids = points.loc[~points["is_depot"], "point_id"].sort_values().to_numpy(dtype=int)
    if not points["point_id"].is_unique or roads.shape != (len(points), len(points)):
        raise ValueError("The point register and road matrix must have matching, unique IDs.")
    if set(points["point_id"]) != set(range(len(points))):
        raise ValueError("Road matrix indices must match the point IDs.")
    roads = roads[np.ix_(ids, ids)]
    distance = np.maximum(roads, roads.T)
    if not np.isfinite(distance).all() or np.any(roads < 0):
        raise ValueError("Road distances must be finite and nonnegative.")
    tree = linkage(squareform(distance), method="complete")
    groups = fcluster(tree, MAX_DISTANCE_M, criterion="distance")
    # Assign sequential cluster IDs in order of the smallest member point ID.
    numbers = {group: i for i, group in enumerate(dict.fromkeys(groups), start=1)}
    by_id = dict(zip(ids, (numbers[group] for group in groups)))
    return points["point_id"].map(by_id).astype("Int64")


def team_table(points: pd.DataFrame) -> pd.DataFrame:
    return points.loc[points["active"] & ~points["is_depot"], TEAM_COLUMNS].sort_values(
        ["cluster_id", "point_id"]
    )
