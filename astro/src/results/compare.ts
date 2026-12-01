import { INDICATOR_NAMES, formatIndicator, formatValue, indicatorHeader } from './labels.ts';
import type { Row, Value } from './model.ts';
import type { Cell, Column, Table } from './table.ts';

export interface Varying {
    varying: string[];
    constant: [string, Value][];
}

const byText = (a: string, b: string) => (a < b ? -1 : a > b ? 1 : 0);

function varyingOf(maps: Record<string, Value>[], excluded: ReadonlySet<string>): Varying {
    const keys = [...new Set(maps.flatMap((m) => Object.keys(m)))].filter((k) => !excluded.has(k)).sort(byText);
    const result: Varying = { varying: [], constant: [] };
    for (const key of keys) {
        const first = maps[0][key];
        if (maps.every((m) => Object.hasOwn(m, key) && m[key] === first)) {
            result.constant.push([key, first]);
        } else {
            result.varying.push(key);
        }
    }
    return result;
}

export function varyingParams(rows: Row[]): Varying {
    return varyingOf(rows.flatMap((r) => (r.call ? [r.call.params] : [])), new Set());
}

export function varyingContext(rows: Row[]): Varying {
    const users = rows.flatMap((r) => (r.call && r.report ? [r.report.context.user] : []));
    return varyingOf(users, new Set(['command_line']));
}

export function indicatorNames(rows: Row[]): string[] {
    const known = new Set(INDICATOR_NAMES);
    const others = new Set(rows.flatMap((r) => Object.keys(r.call?.indicators ?? {})).filter((n) => !known.has(n)));
    return [...INDICATOR_NAMES, ...[...others].sort(byText)];
}

export function sortValue(row: Row, key: string): Value {
    if (key === 'name') return row.name;
    if (key === 'method') return row.call?.method ?? null;
    if (key === 'wall_ns') return row.call?.wall_ns ?? null;
    if (key.startsWith('param:')) return row.call?.params[key.slice('param:'.length)] ?? null;
    if (key.startsWith('context:')) return row.report?.context.user[key.slice('context:'.length)] ?? null;
    return row.call?.indicators?.[key] ?? null;
}

export function sortRows(rows: Row[], key: string, ascending: boolean): Row[] {
    const direction = ascending ? 1 : -1;
    return [...rows].sort((a, b) => {
        const x = sortValue(a, key);
        const y = sortValue(b, key);
        if (x === null || y === null) return x === y ? 0 : x === null ? 1 : -1;
        if (typeof x === 'number' && typeof y === 'number') return (x - y) * direction;
        return byText(String(x), String(y)) * direction;
    });
}

export function comparisonKeys(rows: Row[]): string[] {
    return [
        'name',
        'method',
        ...varyingParams(rows).varying.map((k) => `param:${k}`),
        ...varyingContext(rows).varying.map((k) => `context:${k}`),
        'wall_ns',
        ...indicatorNames(rows),
    ];
}

const valueCell = (v: Value): Cell => ({ text: formatValue(v), raw: v });

function alignOf(values: Value[]): 'l' | 'r' {
    return values.every((v) => v === null || typeof v === 'number') ? 'r' : 'l';
}

export function comparisonTable(rows: Row[]): Table {
    const params = varyingParams(rows).varying;
    const context = varyingContext(rows).varying;
    const indicators = indicatorNames(rows);
    const paramOf = (r: Row, k: string) => r.call?.params[k] ?? null;
    const contextOf = (r: Row, k: string) => (r.call ? (r.report?.context.user[k] ?? null) : null);
    const columns: Column[] = [
        { header: 'Run', csvHeader: 'run', align: 'l' },
        { header: 'Method', csvHeader: 'method', align: 'l' },
        ...params.map((k): Column => ({ header: k, csvHeader: k, align: alignOf(rows.map((r) => paramOf(r, k))) })),
        ...context.map((k): Column => ({ header: k, csvHeader: `user.${k}`, align: alignOf(rows.map((r) => contextOf(r, k))) })),
        { header: 'Time (ms)', csvHeader: 'wall_ns', align: 'r' },
        ...indicators.map((n): Column => ({ header: indicatorHeader(n), csvHeader: n, align: 'r' })),
    ];
    const body = rows.map((r): Cell[] => {
        const call = r.call;
        const method = call ? (call.status === 'ok' ? call.method : `${call.method} [${call.status}]`) : '';
        return [
            { text: r.name, raw: r.name },
            { text: method, raw: call?.method ?? null },
            ...params.map((k) => valueCell(paramOf(r, k))),
            ...context.map((k) => valueCell(contextOf(r, k))),
            call ? { text: (call.wall_ns / 1e6).toFixed(2), raw: call.wall_ns } : { text: '', raw: null },
            ...indicators.map((n): Cell => {
                const v = call?.indicators?.[n] ?? null;
                return { text: formatIndicator(n, v), raw: v };
            }),
        ];
    });
    return { columns, rows: body };
}

export function numericVaryingParams(rows: Row[]): string[] {
    return varyingParams(rows).varying.filter((key) =>
        rows.every((r) => {
            const v = r.call?.params[key];
            return v === undefined || v === null || typeof v === 'number';
        }),
    );
}

export interface ScatterPoint {
    id: string;
    name: string;
    x: number;
    y: number;
    c: number | null;
}

export function scatterData(rows: Row[], x: string, y: string, colourBy: string | null): ScatterPoint[] {
    return rows.flatMap((r) => {
        const vx = r.call?.indicators?.[x];
        const vy = r.call?.indicators?.[y];
        if (typeof vx !== 'number' || typeof vy !== 'number') return [];
        const c = colourBy === null ? null : r.call?.params[colourBy];
        return [{ id: r.id, name: r.name, x: vx, y: vy, c: typeof c === 'number' ? c : null }];
    });
}

export function indicatorsTable(rows: Row[]): Table {
    return {
        columns: [
            { header: 'Indicator', csvHeader: 'indicator', align: 'l' },
            ...rows.map((r): Column => ({ header: r.name, csvHeader: r.name, align: 'r' })),
        ],
        rows: indicatorNames(rows).map((name) => [
            { text: indicatorHeader(name), raw: name },
            ...rows.map((r): Cell => {
                const v = r.call?.indicators?.[name] ?? null;
                return { text: formatIndicator(name, v), raw: v };
            }),
        ]),
    };
}
