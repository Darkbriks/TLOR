import type { Call, Context, PhaseNode, Report, Value } from './model.ts';

export class LoadError extends Error {}

type Json = Record<string, unknown>;

const isObject = (v: unknown): v is Json => typeof v === 'object' && v !== null && !Array.isArray(v);
const text = (v: unknown, fallback: string): string => (typeof v === 'string' ? v : fallback);
const number = (v: unknown): number => (typeof v === 'number' ? v : 0);

function value(v: unknown): Value {
    return typeof v === 'number' || typeof v === 'string' || typeof v === 'boolean' ? v : null;
}

function values(v: unknown): Record<string, Value> {
    return isObject(v) ? Object.fromEntries(Object.entries(v).map(([k, x]) => [k, value(x)])) : {};
}

function numbers(v: unknown): Record<string, number> {
    if (!isObject(v)) return {};
    return Object.fromEntries(Object.entries(v).filter((e): e is [string, number] => typeof e[1] === 'number'));
}

function phases(v: unknown): PhaseNode[] {
    if (!Array.isArray(v)) return [];
    return v.filter(isObject).map((p) => ({
        name: text(p.name, ''),
        count: number(p.count),
        total_ns: number(p.total_ns),
        min_ns: number(p.min_ns),
        max_ns: number(p.max_ns),
        counters: numbers(p.counters),
        children: phases(p.children),
    }));
}

function indicators(v: unknown): Record<string, number | null> | null {
    if (!isObject(v)) return null;
    return Object.fromEntries(Object.entries(v).map(([k, x]) => [k, typeof x === 'number' ? x : null]));
}

function call(v: unknown): Call {
    const c = isObject(v) ? v : {};
    return {
        step: text(c.step, ''),
        method: text(c.method, ''),
        params: values(c.params),
        seed: value(c.seed),
        instance: numbers(c.instance),
        status: text(c.status, 'unknown'),
        wall_ns: number(c.wall_ns),
        phases: phases(c.phases),
        counters: numbers(c.counters),
        indicators: indicators(c.indicators),
    };
}

function context(v: unknown): Context {
    const c = isObject(v) ? v : {};
    const optional = (key: string) => (typeof c[key] === 'string' ? c[key] : undefined);
    return {
        library_version: optional('library_version'),
        git_commit: optional('git_commit'),
        build_type: optional('build_type'),
        compiler: optional('compiler'),
        os: optional('os'),
        started_at: optional('started_at'),
        user: values(c.user),
    };
}

export function parseReport(source: string, path: string): Report | null {
    let json: unknown;
    try {
        json = JSON.parse(source);
    } catch {
        throw new LoadError(`${path}: not valid JSON`);
    }
    if (!isObject(json) || !('schema_version' in json) || !('calls' in json)) return null;
    if (json.schema_version !== 1) {
        throw new LoadError(`${path}: schema version ${String(json.schema_version)} is not supported (expected 1)`);
    }
    if (!Array.isArray(json.calls)) throw new LoadError(`${path}: calls is not a list`);
    return {
        path,
        context: context(json.context),
        phases: phases(json.phases),
        counters: numbers(json.counters),
        calls: json.calls.map(call),
    };
}
