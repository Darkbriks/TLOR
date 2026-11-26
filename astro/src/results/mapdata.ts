import { records } from './csv.ts';

export interface MapPoint {
    id: number;
    lat: number;
    lon: number;
    label: string;
    active: boolean;
    depot: boolean;
}

export interface Road {
    major: boolean;
    coords: [number, number][];
}

const truthy = (value: string) => value.toLowerCase() === 'true';

export function mapPoints(csvText: string): MapPoint[] {
    const columns = ['point_id', 'label', 'latitude', 'longitude', 'active', 'is_depot'] as const;
    return records(csvText, 'active_points.csv', columns).map((r) => ({
        id: Number(r.cell('point_id')),
        lat: Number(r.cell('latitude')),
        lon: Number(r.cell('longitude')),
        label: r.cell('label'),
        active: truthy(r.cell('active')),
        depot: truthy(r.cell('is_depot')),
    }));
}

const MAJOR = new Set(['trunk', 'primary', 'secondary', 'trunk_link', 'primary_link', 'secondary_link']);

type Json = Record<string, unknown>;
const isObject = (v: unknown): v is Json => typeof v === 'object' && v !== null && !Array.isArray(v);

function isMajor(highway: unknown): boolean {
    const classes = Array.isArray(highway) ? highway : [highway];
    return classes.some((c) => typeof c === 'string' && MAJOR.has(c));
}

function distanceToSegment(p: number[], a: number[], b: number[]): number {
    const dx = b[0] - a[0];
    const dy = b[1] - a[1];
    const length2 = dx * dx + dy * dy;
    const t = length2 === 0 ? 0 : Math.max(0, Math.min(1, ((p[0] - a[0]) * dx + (p[1] - a[1]) * dy) / length2));
    return Math.hypot(p[0] - (a[0] + t * dx), p[1] - (a[1] + t * dy));
}

function keptIndices(points: number[][], tolerance: number): number[] {
    const keep = new Array<boolean>(points.length).fill(false);
    keep[0] = true;
    keep[points.length - 1] = true;
    const stack: [number, number][] = [[0, points.length - 1]];
    while (stack.length > 0) {
        const [first, last] = stack.pop()!;
        let farthest = -1;
        let distance = tolerance;
        for (let i = first + 1; i < last; ++i) {
            const d = distanceToSegment(points[i], points[first], points[last]);
            if (d > distance) {
                distance = d;
                farthest = i;
            }
        }
        if (farthest >= 0) {
            keep[farthest] = true;
            stack.push([first, farthest], [farthest, last]);
        }
    }
    return keep.flatMap((k, i) => (k ? [i] : []));
}

const round5 = (v: number) => Math.round(v * 1e5) / 1e5;

export function simplifyRoads(geojson: unknown, toleranceM: number): Road[] {
    const features = isObject(geojson) && Array.isArray(geojson.features) ? geojson.features : [];
    const lines = features.flatMap((f) => {
        if (!isObject(f) || !isObject(f.geometry) || f.geometry.type !== 'LineString') return [];
        const coords = f.geometry.coordinates;
        if (!Array.isArray(coords) || coords.length < 2) return [];
        return [{ major: isMajor(isObject(f.properties) ? f.properties.highway : undefined), coords: coords as number[][] }];
    });
    const latitudes = lines.flatMap((l) => l.coords.map((c) => c[1]));
    const lat0 = latitudes.reduce((a, b) => a + b, 0) / Math.max(1, latitudes.length);
    const kx = Math.cos((lat0 * Math.PI) / 180) * 111320;
    const ky = 110540;
    return lines.map((l) => {
        const projected = l.coords.map((c) => [c[0] * kx, c[1] * ky]);
        const coords = keptIndices(projected, toleranceM).map((i): [number, number] => [round5(l.coords[i][0]), round5(l.coords[i][1])]);
        return { major: l.major, coords };
    });
}
