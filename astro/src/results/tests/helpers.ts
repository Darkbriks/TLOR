import { readdirSync, readFileSync, statSync } from 'node:fs';
import { join, relative, sep } from 'node:path';
import type { InputFile } from '../model.ts';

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
