import type { Call, PhaseNode, Row } from './model.ts';
import { escapeLatex, type Cell, type Table } from './table.ts';

export interface FlatPhase {
    path: string;
    name: string;
    depth: number;
    node: PhaseNode;
    share: number;
    mean_ns: number;
}

export function selfNs(node: PhaseNode): number {
    return Math.max(0, node.total_ns - node.children.reduce((sum, child) => sum + child.total_ns, 0));
}

function flatten(phases: PhaseNode[], parentTotal: number, depth: number, prefix: string): FlatPhase[] {
    return phases.flatMap((node) => {
        const path = prefix === '' ? node.name : `${prefix}/${node.name}`;
        const flat: FlatPhase = {
            path,
            name: node.name,
            depth,
            node,
            share: parentTotal > 0 ? node.total_ns / parentTotal : 0,
            mean_ns: node.count > 0 ? node.total_ns / node.count : 0,
        };
        return [flat, ...flatten(node.children, node.total_ns, depth + 1, path)];
    });
}

export function flattenPhases(phases: PhaseNode[], parentTotal: number): FlatPhase[] {
    return flatten(phases, parentTotal, 0, '');
}

const ms = (ns: number): Cell => ({ text: (ns / 1e6).toFixed(3), raw: ns });

export function counterText(counters: Record<string, number>): string {
    return Object.entries(counters)
        .map(([name, value]) => `${name}=${value}`)
        .join(', ');
}

export function phaseTable(call: Call): Table {
    return {
        columns: [
            { header: 'Phase', csvHeader: 'path', align: 'l' },
            { header: 'Count', csvHeader: 'count', align: 'r' },
            { header: 'Total (ms)', csvHeader: 'total_ns', align: 'r' },
            { header: 'Mean (ms)', csvHeader: 'mean_ns', align: 'r' },
            { header: 'Min (ms)', csvHeader: 'min_ns', align: 'r' },
            { header: 'Max (ms)', csvHeader: 'max_ns', align: 'r' },
            { header: 'Share (%)', csvHeader: 'share', align: 'r' },
            { header: 'Counters', csvHeader: 'counters', align: 'l' },
        ],
        rows: flattenPhases(call.phases, call.wall_ns).map((p) => [
            {
                text: p.name,
                raw: p.path,
                latex: `${'\\quad'.repeat(p.depth)}${p.depth > 0 ? ' ' : ''}${escapeLatex(p.name)}`,
            },
            { text: String(p.node.count), raw: p.node.count },
            ms(p.node.total_ns),
            ms(p.mean_ns),
            ms(p.node.min_ns),
            ms(p.node.max_ns),
            { text: (p.share * 100).toFixed(1), raw: p.share },
            { text: counterText(p.node.counters), raw: counterText(p.node.counters) },
        ]),
    };
}

export interface PhaseEntry {
    phase: string;
    row: string;
    name: string;
    total_ns: number;
}

export function topLevelComparison(rows: Row[]): PhaseEntry[] {
    return rows.flatMap((r) =>
        r.call ? r.call.phases.map((p) => ({ phase: p.name, row: r.id, name: r.name, total_ns: p.total_ns })) : [],
    );
}
