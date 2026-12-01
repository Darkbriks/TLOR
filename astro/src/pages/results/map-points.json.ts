import type { APIRoute } from 'astro';
import { readFile } from 'node:fs/promises';
import path from 'node:path';
import { mapPoints } from '../../results/mapdata.ts';

const source = path.resolve(process.cwd(), '..', 'data', 'tables', 'active_points.csv');

export const GET: APIRoute = async () => {
    const text = await readFile(source, 'utf8').catch((error: unknown) => {
        throw new Error(`map points: cannot read ${source}: ${String(error)}`);
    });
    return new Response(JSON.stringify(mapPoints(text)), { headers: { 'Content-Type': 'application/json' } });
};
