import { isCandidate } from '../load.ts';
import type { InputFile } from '../model.ts';

const SKIPPED_DIRECTORIES = new Set(['node_modules', '.git']);

function fileOf(entry: FileSystemFileEntry): Promise<File> {
    return new Promise((resolve, reject) => entry.file(resolve, reject));
}

function entriesOf(reader: FileSystemDirectoryReader): Promise<FileSystemEntry[]> {
    return new Promise((resolve, reject) => reader.readEntries(resolve, reject));
}

async function walk(entry: FileSystemEntry, out: InputFile[]): Promise<void> {
    if (entry.isFile) {
        const path = entry.fullPath.replace(/^\//, '');
        if (!isCandidate(path)) return;
        const file = await fileOf(entry as FileSystemFileEntry);
        out.push({ path, text: await file.text() });
    } else if (entry.isDirectory && !SKIPPED_DIRECTORIES.has(entry.name)) {
        const reader = (entry as FileSystemDirectoryEntry).createReader();
        for (let batch = await entriesOf(reader); batch.length > 0; batch = await entriesOf(reader)) {
            await Promise.all(batch.map((child) => walk(child, out)));
        }
    }
}

export async function readDrop(event: DragEvent): Promise<InputFile[]> {
    const dropped = [...(event.dataTransfer?.items ?? [])]
        .filter((item) => item.kind === 'file')
        .map((item) => ({ entry: item.webkitGetAsEntry(), file: item.getAsFile() }));
    const files: InputFile[] = [];
    await Promise.all(
        dropped.map(async ({ entry, file }) => {
            if (entry) return walk(entry, files);
            if (file && isCandidate(file.name)) files.push({ path: file.name, text: await file.text() });
        }),
    );
    return files;
}

export async function readInput(input: HTMLInputElement): Promise<InputFile[]> {
    const picked = [...(input.files ?? [])]
        .map((file) => ({ file, path: file.webkitRelativePath || file.name }))
        .filter(({ path }) => isCandidate(path));
    return Promise.all(picked.map(async ({ file, path }) => ({ path, text: await file.text() })));
}

export function downloadBlob(blob: Blob, fileName: string): void {
    const url = URL.createObjectURL(blob);
    const link = document.createElement('a');
    link.href = url;
    link.download = fileName;
    document.body.append(link);
    link.click();
    link.remove();
    setTimeout(() => URL.revokeObjectURL(url), 1000);
}
