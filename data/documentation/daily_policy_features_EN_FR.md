# daily_policy_features.csv

## English

Daily predicted state under the selected point-specific collection threshold.

Recommended use: Main hand-off to routing/scheduling. recommended_collection is a planning signal, not a final vehicle route.

## Français

État journalier prédit selon le seuil de collecte sélectionné pour chaque point.

Utilisation recommandée : Transmission principale au routage/ordonnancement. recommended_collection est un signal de planification, pas une tournée finale de véhicule.

## Columns / Colonnes

| # | Column / Colonne | Type | Unit / Unité | English description | Description française | Notes |
|---:|---|---|---|---|---|---|
| 1 | `point_id` | integer | — | Internal numeric point identifier; matches point order in points.csv and the distance/time matrices. | Identifiant numérique interne du point ; correspond à l'ordre des points dans points.csv et dans les matrices de distance/temps. | 0–328; point 328 is the depot |
| 2 | `date` | date | YYYY-MM-DD | Calendar date. | Date calendaire. | ISO 8601 |
| 3 | `daily_l` | number | litres/day | Forecast volume generated at the point during the day. | Volume prévu généré au point pendant la journée. | Provided linear forecast |
| 4 | `daily_kg` | number | kg/day | Forecast material generated at the point during the day. | Matière prévue générée au point pendant la journée. | Provided linear forecast |
| 5 | `capacity_l` | number | litres | Working container capacity assigned to the point, based on the modal observed capacity. | Capacité de travail du conteneur attribuée au point, basée sur la capacité observée la plus fréquente. | May be blank for inactive points without observations |
| 6 | `capacity_kg` | number | kg | Working container capacity in kilograms, converted with the point-specific kg-per-litre ratio. | Capacité de travail du conteneur en kilogrammes, convertie avec le ratio kg par litre propre au point. | Canonical capacity field for optimization |
| 7 | `selected_threshold` | number | fraction of capacity | Point-specific threshold selected in point_policy.csv. | Seuil spécifique au point sélectionné dans point_policy.csv. | 0–1 |
| 8 | `initial_inventory_l` | number | litres | Estimated volume already present at the start of the horizon. | Volume estimé déjà présent au début de l'horizon. | Back-cast from the first observed collection |
| 9 | `initial_inventory_kg` | number | kg | Estimated mass already present at the start of the horizon. | Masse estimée déjà présente au début de l'horizon. | Derived from point-specific density |
| 10 | `predicted_inventory_l` | number | litres | Simulated volume immediately after adding the day's demand and before a triggered reset. | Volume simulé immédiatement après l'ajout de la demande du jour et avant une remise à zéro déclenchée. |  |
| 11 | `predicted_inventory_kg` | number | kg | Simulated mass immediately after adding the day's demand and before a triggered reset. | Masse simulée immédiatement après l'ajout de la demande du jour et avant une remise à zéro déclenchée. |  |
| 12 | `predicted_fill_rate` | number | fraction | Predicted inventory volume divided by point capacity. | Volume de stock prévu divisé par la capacité du point. |  |
| 13 | `estimated_days_to_fill_from_empty` | number | days | Estimated time required for an empty container to reach 100% capacity at the forecast daily volume. | Temps estimé nécessaire pour qu'un conteneur vide atteigne 100 % de sa capacité au volume journalier prévu. | `capacity_l / daily_l`; 9999 means daily_l = 0 |
| 14 | `recommended_collections_per_week` | number | collections/week | Required collection frequency, with a minimum of one visit per week. | Fréquence de collecte requise, avec au minimum une visite par semaine. | `max(1, 7 × daily_l / (capacity_l × selected_threshold))` |
| 15 | `estimated_days_until_capacity` | integer | days | Floor estimate of days remaining before capacity is reached at the current daily volume. | Estimation entière du nombre de jours restant avant d'atteindre la capacité au volume journalier actuel. | 9999 means daily_l = 0 |
| 16 | `days_since_last_collection` | integer | days | Number of calendar days since the previous simulated collection; before the first collection, days elapsed since the start of the forecast. | Nombre de jours calendaires depuis la collecte simulée précédente ; avant la première collecte, nombre de jours écoulés depuis le début de la prévision. | 0 on the first forecast day; 1 on the day after a collection |
| 17 | `days_until_overflow` | integer | days | Estimated number of days until capacity is reached at the current forecast daily volume; 0 means the point is already full or overflowing. | Nombre estimé de jours avant d'atteindre la capacité au volume journalier prévu actuel ; 0 signifie que le point est déjà plein ou en débordement. | 9999 means daily_l = 0 |
| 18 | `overflow_risk` | number | normalized score | Urgency of overflow within a seven-day planning horizon, from 0 (more than seven days away) to 1 (already full). | Urgence de débordement sur un horizon de planification de sept jours, de 0 (à plus de sept jours) à 1 (déjà plein). | `clip((8 - days_until_overflow) / 7, 0, 1)` |
| 19 | `collection_priority` | number | normalized score | Weighted collection priority combining fill urgency (40%), overflow risk (35%), waiting time (15%), and expected daily volume (10%). | Priorité pondérée de collecte combinant l'urgence de remplissage (40 %), le risque de débordement (35 %), le temps d'attente (15 %) et le volume journalier prévu (10 %). | 0–1; rank higher values first after mandatory points |
| 20 | `mandatory_collection` | boolean | — | Hard routing signal: True at the weekly service deadline, when the point is full/overflowing, or when capacity is expected no later than the next day. | Signal de routage impératif : vrai à l'échéance hebdomadaire, lorsque le point est plein/en débordement, ou lorsque la capacité devrait être atteinte au plus tard le lendemain. | Guarantees at least one collection in every rolling seven-day window; must be handled before optional points |
| 21 | `recommended_collection` | boolean | — | True when the selected fill threshold, imminent-capacity condition, or weekly service deadline is reached; the simulation then resets inventory. | Vrai lorsque le seuil de remplissage sélectionné, la condition de capacité imminente ou l'échéance hebdomadaire est atteint ; la simulation remet ensuite le stock à zéro. | Includes every mandatory collection; planning signal only, not a final route |
| 22 | `inventory_l_end_of_day` | number | litres | Inventory remaining after the day's collection decision. | Stock restant après la décision de collecte du jour. | Zero when collection is triggered |
| 23 | `inventory_kg_end_of_day` | number | kg | Mass remaining after the day's collection decision. | Masse restante après la décision de collecte du jour. | Zero when collection is triggered |
