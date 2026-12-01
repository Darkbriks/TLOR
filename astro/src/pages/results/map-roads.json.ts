import type { APIRoute } from 'astro';
import { readFile } from 'node:fs/promises';
import path from 'node:path';
import { simplifyRoads } from '../../results/mapdata.ts';

const source = path.resolve(process.cwd(), '..', 'Maps', 'offline map', 'data', 'Serre-poncon.json');

export const GET: APIRoute = async () => {
    const text = await readFile(source, 'utf8').catch((error: unknown) => {
        throw new Error(`map roads: cannot read ${source}: ${String(error)}`);
    });
    return new Response(JSON.stringify(simplifyRoads(JSON.parse(text), 5)), { headers: { 'Content-Type': 'application/json' } });
};
