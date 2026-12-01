import { downloadBlob } from '../browser/files.ts';
import { PRINT_FONT, type Figure } from '../figures/common.ts';
import { slug } from '../state.ts';

export type ExportFormat = 'pdf' | 'svg' | 'png';

export function cmToPt(cm: number): number {
    return (cm * 72) / 2.54;
}

export function fileName(figureId: string, rowNames: string[], ext: string): string {
    const names = rowNames.map(slug).filter((n) => n !== '');
    const shown = names.slice(0, 3).join('-vs-');
    const more = names.length > 3 ? `-and-${names.length - 3}-more` : '';
    return `${figureId}${shown === '' ? '' : `_${shown}${more}`}.${ext}`;
}

function prepare(svg: SVGSVGElement, fontSize: number): { width: number; height: number } {
    for (const style of svg.querySelectorAll('style')) style.remove();
    for (const e of [svg, ...svg.querySelectorAll('*')]) {
        if (e.getAttribute('fill') === 'currentColor') e.setAttribute('fill', 'black');
        if (e.getAttribute('stroke') === 'currentColor') e.setAttribute('stroke', 'black');
    }
    svg.setAttribute('font-family', PRINT_FONT);
    svg.setAttribute('font-size', String(fontSize));
    svg.style.removeProperty('font-family');
    svg.style.removeProperty('font-size');
    const width = Number(svg.getAttribute('width'));
    const height = Number(svg.getAttribute('height'));
    svg.setAttribute('viewBox', `0 0 ${width} ${height}`);
    return { width, height };
}

async function toPdf(svg: SVGSVGElement, width: number, height: number): Promise<Blob> {
    const { jsPDF } = await import('jspdf');
    await import('svg2pdf.js');
    const doc = new jsPDF({ unit: 'pt', format: [width, height], orientation: width > height ? 'landscape' : 'portrait' });
    await doc.svg(svg, { x: 0, y: 0, width, height });
    return doc.output('blob');
}

async function toPng(svg: SVGSVGElement, width: number, height: number): Promise<Blob> {
    const scale = 300 / 72;
    const image = new Image();
    image.src = `data:image/svg+xml;charset=utf-8,${encodeURIComponent(new XMLSerializer().serializeToString(svg))}`;
    await image.decode();
    const canvas = document.createElement('canvas');
    canvas.width = Math.round(width * scale);
    canvas.height = Math.round(height * scale);
    const context = canvas.getContext('2d')!;
    context.fillStyle = 'white';
    context.fillRect(0, 0, canvas.width, canvas.height);
    context.drawImage(image, 0, 0, canvas.width, canvas.height);
    return new Promise((resolve, reject) =>
        canvas.toBlob((blob) => (blob ? resolve(blob) : reject(new Error('PNG export failed'))), 'image/png'),
    );
}

export async function exportFigure(figure: Figure, format: ExportFormat, widthCm: number, name: string): Promise<void> {
    const host = document.createElement('div');
    host.style.cssText = 'position:absolute;left:-100000px;top:0;color:black;background:white;';
    document.body.append(host);
    try {
        const svg = figure({ width: cmToPt(widthCm), fontSize: 9, print: true });
        host.append(svg);
        const { width, height } = prepare(svg, 9);
        if (format === 'svg') {
            const copy = svg.cloneNode(true) as SVGSVGElement;
            copy.setAttribute('width', `${widthCm}cm`);
            copy.setAttribute('height', `${((height * 2.54) / 72).toFixed(3)}cm`);
            const text = new XMLSerializer().serializeToString(copy);
            downloadBlob(new Blob([text], { type: 'image/svg+xml' }), name);
        } else if (format === 'pdf') {
            downloadBlob(await toPdf(svg, width, height), name);
        } else {
            downloadBlob(await toPng(svg, width, height), name);
        }
    } finally {
        host.remove();
    }
}
