import type { MapPoint } from './mapdata.ts';
import type { Row } from './model.ts';

export interface Segment {
    route: number;
    from: MapPoint;
    to: MapPoint;
}

export function routeSegments(routes: number[][], points: ReadonlyMap<number, MapPoint>): { segments: Segment[]; missing: number[] } {
    const segments: Segment[] = [];
    const missing = new Set<number>();
    routes.forEach((route, index) => {
        let previous: MapPoint | null = null;
        for (const node of route) {
            const point = points.get(node);
            if (!point) {
                missing.add(node);
                continue;
            }
            if (previous) segments.push({ route: index, from: previous, to: point });
            previous = point;
        }
    });
    return { segments, missing: [...missing].sort((a, b) => a - b) };
}

export function mapDates(rows: Row[]): string[] {
    return [...new Set(rows.flatMap((r) => [...(r.solution?.routes.keys() ?? [])]))].sort();
}
