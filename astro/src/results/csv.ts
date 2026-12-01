import type { RouteStat, ScheduleEntry } from './model.ts';
import { LoadError } from './report.ts';

export interface CsvRecord {
    line: number;
    cell: (name: string) => string;
}

export function records(text: string, path: string, required: readonly string[]): CsvRecord[] {
    const lines = text.replace(/^\uFEFF/, '').split(/\r?\n/);
    const header = (lines[0] ?? '').split(';').map((s) => s.trim());
    for (const name of required) {
        if (!header.includes(name)) throw new LoadError(`${path}: missing column ${name}`);
    }
    const result: CsvRecord[] = [];
    lines.slice(1).forEach((raw, i) => {
        if (raw.trim() === '') return;
        const cells = raw.split(';').map((s) => s.trim());
        result.push({ line: i + 2, cell: (name) => cells[header.indexOf(name)] ?? '' });
    });
    return result;
}

function number(r: CsvRecord, name: string, path: string): number {
    const raw = r.cell(name);
    const n = raw === '' ? Number.NaN : Number(raw);
    if (!Number.isFinite(n)) throw new LoadError(`${path} line ${r.line}: '${raw}' is not a number`);
    return n;
}

export function parseRouteStatistics(text: string, path: string): RouteStat[] {
    const columns = ['date', 'route', 'truck', 'distance', 'duration', 'load_kg', 'points'] as const;
    return records(text, path, columns).map((r) => ({
        date: r.cell('date'),
        route: number(r, 'route', path),
        truck: number(r, 'truck', path),
        distance: number(r, 'distance', path),
        duration: number(r, 'duration', path),
        load_kg: number(r, 'load_kg', path),
        points: number(r, 'points', path),
    }));
}

export function parseCollectionSchedule(text: string, path: string): ScheduleEntry[] {
    const columns = ['date', 'point_id', 'collected_kg', 'fill_rate'] as const;
    return records(text, path, columns).map((r) => ({
        date: r.cell('date'),
        point_id: number(r, 'point_id', path),
        collected_kg: number(r, 'collected_kg', path),
        fill_rate: number(r, 'fill_rate', path),
    }));
}

export function parseRoutes(text: string, path: string): number[][] {
    let json: unknown;
    try {
        json = JSON.parse(text);
    } catch {
        throw new LoadError(`${path}: not valid JSON`);
    }
    const valid =
        Array.isArray(json) &&
        json.every((route) => Array.isArray(route) && route.every((node) => Number.isInteger(node)));
    if (!valid) throw new LoadError(`${path}: not a list of routes`);
    return json as number[][];
}
