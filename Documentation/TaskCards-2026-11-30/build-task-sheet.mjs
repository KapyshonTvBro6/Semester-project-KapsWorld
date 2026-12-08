import fs from 'node:fs/promises';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { createRequire } from 'node:module';
const resolve = createRequire(process.argv[2]);
const { Workbook, SpreadsheetFile } = await import(pathToFileURL(resolve.resolve('@oai/artifact-tool')));

const tasks = JSON.parse(await fs.readFile(new URL('./tasks.json', import.meta.url), 'utf8'));
const hours = ['12–18','8–12','4–6','8–14','6–10','8–12','6–10','4–7','8–14','4–6','8–14','4–7','10–16','5–8'];
if (tasks.length !== hours.length) throw new Error('Unexpected task count');
const wb = Workbook.create();
const s = wb.worksheets.add('Задачи');
const rows = [
  ['Название задачи','Ответственный','Оценка, раб. ч','Отчёт'],
  ['Пример — Дверь боевой комнаты','Имя участника','3–5','Что сделал: дверь закрывается при входе и открывается после победы.\nКак сделал: в Blueprint добавил триггер входа и счётчик живых врагов.\nПроверил: после гибели последнего врага дверь открылась.'],
  ...tasks.map(([id,name,priority,owner],i) => [id + ' · ' + name + (id === '13' ? ' (после основного цикла)' : ''),owner === '___' ? '' : owner,hours[i],''])
];
s.getRange('A1:D16').values = rows;
s.getRange('A1:D16').format.wrapText = true;
s.getRange('A1:D16').format.verticalAlignment = 'center';
for (const [col,width] of [['A',310],['B',150],['C',135],['D',610]]) s.getRange(col+'1:'+col+'16').format.columnWidthPx = width;
s.getRange('A1:D1').format.fill = '#28483D';
s.getRange('A1:D1').format.font.color = '#FFFFFF';
s.getRange('A1:D1').format.font.bold = true;
s.getRange('A1:D1').format.rowHeightPx = 33;
s.getRange('A2:D2').format.fill = '#FFF1D5';
s.getRange('A2:D2').format.rowHeightPx = 90;
for (let i=3;i<=16;i++){
  const row=s.getRange(`A${i}:D${i}`);
  row.format.fill = i%2 ? '#F3F6F4' : '#FFFFFF';
  row.format.rowHeightPx = 46;
}
s.freezePanes.freezeRows(2);
const xlsx = await SpreadsheetFile.exportXlsx(wb);
await xlsx.save(fileURLToPath(new URL('./KapsWorld-Задачи.xlsx', import.meta.url)));
