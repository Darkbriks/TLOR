# Collection point clusters / Groupes de points de collecte

Geographic groups for active collection points based on road distances. Join to the daily schedule on point_id. Cluster IDs are shared across dates. Complete-linkage clustering uses the longer of the two directed distances from the project road matrix. The 5 km limit applies to every pair in a group. All 328 collection sites participate, including inactive sites. The depot is excluded. This export contains only active sites. The limit is a planning choice. Vehicle capacity and collection dates are handled separately.

Groupes géographiques des points de collecte actifs selon les distances routières. Relier au planning quotidien via point_id. Les groupes sont communs à toutes les dates. La classification hiérarchique à liaison complète utilise la plus longue des deux distances routières directionnelles. Le seuil de 5 km s’applique à chaque paire du groupe. Les 328 sites de collecte participent, y compris les sites inactifs. Le dépôt est exclu. Seuls les sites actifs figurent dans cet export. Le seuil est un choix de planification. La capacité des véhicules et les dates de collecte sont traitées séparément.

| Column / Colonne | English | Français |
|---|---|---|
| `cluster_id` | Road-distance cluster ID. Each pair of sites in the cluster is within 5 km in both directions. | Numéro du groupe routier. Chaque paire de sites du groupe est distante de 5 km au maximum dans les deux sens. |
| `point_id` | Internal numeric point identifier; matches point order in points.csv and the distance/time matrices. | Identifiant numérique interne du point ; correspond à l'ordre des points dans points.csv et dans les matrices de distance/temps. |
| `identifiant` | Original external identifier supplied for the point. | Identifiant externe d'origine fourni pour le point. |
| `label` | Normalized human-readable point name. | Nom normalisé et lisible du point. |
| `commune` | Municipality containing the point. | Commune dans laquelle se trouve le point. |
| `latitude` | Geographic latitude in WGS84. | Latitude géographique en WGS84. |
| `longitude` | Geographic longitude in WGS84. | Longitude géographique en WGS84. |
