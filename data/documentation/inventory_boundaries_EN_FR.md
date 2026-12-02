# inventory_boundaries.csv

## English

Initial and ending simulated inventory for every active collection point over the forecast horizon. The initial inventory is back-cast from the first observed collection rather than assumed to be zero.

## Français

Stock simulé initial et final pour chaque point de collecte actif sur l'horizon de prévision. Le stock initial est rétro-estimé à partir de la première collecte observée au lieu d'être supposé nul.

## Columns / Colonnes

| # | Column / Colonne | Unit / Unité | Description |
|---:|---|---|---|
| 1 | `point_id` | — | Collection-point identifier / Identifiant du point de collecte |
| 2 | `horizon_start_date` | date | First forecast date / Première date de prévision |
| 3 | `horizon_end_date` | date | Last forecast date / Dernière date de prévision |
| 4 | `capacity_l` | litres | Container capacity / Capacité du conteneur |
| 5 | `capacity_kg` | kg | Capacity expressed as mass / Capacité exprimée en masse |
| 6 | `initial_inventory_l` | litres | Estimated starting volume / Volume initial estimé |
| 7 | `initial_inventory_kg` | kg | Estimated starting mass / Masse initiale estimée |
| 8 | `initial_fill_rate` | fraction | Starting fill rate / Taux de remplissage initial |
| 9 | `ending_inventory_l` | litres | Simulated volume after the last day's decision / Volume simulé après la décision du dernier jour |
| 10 | `ending_inventory_kg` | kg | Simulated mass after the last day's decision / Masse simulée après la décision du dernier jour |
| 11 | `ending_fill_rate` | fraction | Ending fill rate / Taux de remplissage final |
| 12 | `initial_inventory_reference_date` | date | First actual collection used for back-casting / Première collecte réelle utilisée pour la rétro-estimation |
| 13 | `initial_inventory_method` | — | Estimation method / Méthode d'estimation |
