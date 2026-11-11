/**
 * Download rows as a PDF file.
 *
 * Without a PDF library available, this opens a print-ready HTML document in a
 * new window and triggers the browser's print dialog (choose "Save as PDF").
 * Cells are rendered in a table so columns and rows survive.
 *
 * @param {string} title Document title.
 * @param {Array<{header:string, value:(row:any)=>any}>} columns Column descriptors.
 * @param {Array<any>} rows Row data.
 */
export function exportPdf(title, columns, rows) {
    const escape = (value) => {
        const text = value === null || value === undefined ? '' : String(value);
        return text
            .replace(/&/g, '&amp;')
            .replace(/</g, '&lt;')
            .replace(/>/g, '&gt;');
    };
    const headerCells = columns.map((c) => `<th>${escape(c.header)}</th>`).join('');
    const bodyRows = rows
        .map((row) => `<tr>${columns.map((c) => `<td>${escape(c.value(row))}</td>`).join('')}</tr>`)
        .join('');
    const html = `<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8" />
<title>${escape(title)}</title>
<style>
  body { font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif; margin: 24px; color: #1e293b; }
  h1 { font-size: 18px; margin: 0 0 16px; }
  table { width: 100%; border-collapse: collapse; font-size: 12px; }
  th, td { border: 1px solid #cbd5e1; padding: 6px 8px; text-align: left; }
  th { background: #f1f5f9; font-weight: 600; }
  tr:nth-child(even) td { background: #f8fafc; }
  @media print { body { margin: 0; } }
</style>
</head>
<body>
<h1>${escape(title)}</h1>
<table>
  <thead><tr>${headerCells}</tr></thead>
  <tbody>${bodyRows}</tbody>
</table>
</body>
</html>`;
    const win = window.open('', '_blank');
    if (!win) return;
    win.document.open();
    win.document.write(html);
    win.document.close();
    win.focus();
    win.print();
}