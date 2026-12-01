import { readdirSync, readFileSync, statSync } from 'node:fs';
import { join, relative, sep } from 'node:path';
import type { Call, InputFile, Report, Row, Value } from '../model.ts';

const fixtures = join(import.meta.dirname, 'fixtures');

export function fixtureFiles(dir: string): InputFile[] {
    const files: InputFile[] = [];
    const walk = (path: string) => {
        for (const name of readdirSync(path).sort()) {
            const full = join(path, name);
            if (statSync(full).isDirectory()) {
                walk(full);
            } else {
                files.push({ path: relative(fixtures, full).split(sep).join('/'), text: readFileSync(full, 'utf8') });
            }
        }
    };
    walk(join(fixtures, dir));
    return files;
}

export function reportText(over: { calls?: object[]; user?: object; schema_version?: number } = {}): string {
    const call = (c: object) => ({
        step: 'rolling',
        method: 'threshold+nearest_neighbour',
        params: {},
        seed: null,
        instance: {},
        status: 'ok',
        wall_ns: 1,
        phases: [],
        counters: {},
        series: {},
        indicators: { distance_m: 1 },
        ...c,
    });
    return JSON.stringify({
        schema_version: over.schema_version ?? 1,
        context: { user: over.user ?? {} },
        phases: [],
        counters: {},
        calls: (over.calls ?? [{}]).map(call),
    });
}

let nextRow = 0;

export function rowWith(
    params: Record<string, Value>,
    user: Record<string, Value> = {},
    indicators: Record<string, number | null> = {},
): Row {
    const n = nextRow++;
    const call: Call = {
        step: 'rolling',
        method: 'threshold+nearest_neighbour',
        params,
        seed: null,
        instance: {},
        status: 'ok',
        wall_ns: 1,
        phases: [],
        counters: {},
        indicators,
    };
    const report: Report = { path: `r${n}/report.json`, context: { user }, phases: [], counters: {}, calls: [call] };
    return { id: `r${n}/report.json#0`, name: `r${n}`, dir: `r${n}`, report, callIndex: 0, call, solution: null };
}

export function withRoutes(dates: string[]): Row {
    const n = nextRow++;
    const routes = new Map<string, number[][]>(dates.map((d) => [d, []]));
    return {
        id: `w${n}/`,
        name: `w${n}`,
        dir: `w${n}`,
        report: null,
        callIndex: null,
        call: null,
        solution: { routes, routeStats: null, schedule: null },
    };
}
