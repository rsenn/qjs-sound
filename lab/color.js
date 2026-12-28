/*
 * color.js - ANSI colors for the lab shell: the output of the directives and
 * the .help text (see shell.js).
 */
import { kinds } from './evolve.js';

/* colors of the xterm-256 palette, picked to stay readable on black */
const sgr = code => s => `\x1b[${code}m${s}\x1b[0m`;
const fg = (n, style = '') => sgr(`${style}38;5;${n}`);

const head = fg(216, '1;'); /* peach */
const name = fg(117); /* sky blue */
const kind = fg(111); /* cornflower */
const key = fg(146); /* lavender gray */
const text = fg(151); /* sage */
const number = fg(223); /* sand */
const note = fg(182); /* mauve */
const dim = fg(243); /* gray */
const mark = fg(120, '1;'); /* light green */
const error = fg(210, '1;'); /* salmon */

/* one alternative per token; the group that matched picks its color */
const tokens = new RegExp(
  [
    /(^\s*[\w.\/-]+(?=:(?: |$))|^[A-Za-z_][\w.]*(?=\s{2,}))/, // label, first column
    /("(?:[^"\\]|\\.)*"(?=:))/, // JSON key
    /("(?:[^"\\]|\\.)*"|'[^']*')/, // quoted
    /((?<![\w.])\.?\.?\/[\w.\/-]+)/, // path
    /(\b[A-Za-z_]\w*(?==))/, // key=
    /(\b[A-G]#?-?\d\b)/, // note name
    /((?<![\w.])-?\d+(?:\.\d+)?(?![\w]))/, // number
    /((?<=\d )(?:s|ms|Hz|ch|BPM|frames)\b)/, // unit
    /((?<= )\*(?:in|out)?(?![\w]))/, // default device
    /(\b[A-Za-z_][\w.]*\b)/ // word
  ]
    .map(r => r.source)
    .join('|'),
  'g'
);

const styles = [name, key, text, text, key, note, number, dim, mark];

/* a line of directive output with colors: paint('t: 3.00 s') colors the
 * label, the number and the unit */
export function paint(line) {
  if(line.startsWith('error:')) return error(line);

  return line.replace(tokens, (m, ...groups) => {
    const i = groups.slice(0, styles.length + 1).findIndex(g => g !== undefined);

    /* a plain word is colored only when it names a node kind */
    return i == styles.length ? (kinds.has(m) ? kind(m) : m) : styles[i](m);
  });
}

/* the sections of .help; a directive named in none goes under "Other" */
export const groups = {
  'Node graph': ['node', 'connect', 'set', 'drop', 'nodes', 'kinds', 'save', 'load'],
  'Render and play': ['render', 'sweep', 'play', 'stop', 'buffers'],
  'Files and devices': ['read', 'write', 'info', 'record', 'devices'],
  'Edit buffers': ['cut', 'concat', 'mix', 'filter', 'resample', 'stretch'],
  Analyze: ['pitch', 'onsets', 'tempo', 'notes'],
  'MIDI and breeding': ['midi', 'breed']
};

/* "[as=BUF] FILE" with placeholders, keys and punctuation colored */
const syntax = s => s.replace(/([A-Za-z_]\w*=)|([A-Z][A-Z_.]*\b)|([\[\]|]|\.\.\.)|([\w.-]+)/g, (m, k, place, punct) => (k ? key(m) : place ? number(m) : punct ? dim(m) : text(m)));

/* words of an argument list; a [group] is not broken */
const wrap = (args, width) => {
  const lines = [''];

  for(const w of args.match(/(?:\[[^\]]*\]|[^\s[]+)+/g) ?? []) {
    const last = lines.length - 1;

    if(lines[last] && lines[last].length + w.length + 1 > width) lines.push(w);
    else lines[last] += (lines[last] ? ' ' : '') + w;
  }

  return lines;
};

/* the .help text.
 *
 *   object    commands  name to { help }; help is "ARGS  description", or
 *                       a list of such strings, one per form
 *   string[]  builtins  [name, description] of the repl's own directives
 *   number    width     terminal columns
 *
 *   returns  string  colored, without a trailing newline */
export function helpText(commands, builtins = [], width = 80) {
  const out = [];
  const column = 13; /* where arguments and descriptions start */
  const pad = ' '.repeat(column);
  const label = n => '  ' + name('.' + n) + ' '.repeat(Math.max(1, column - 3 - n.length));
  const split = help => {
    const parts = help.split(/ {2,}/);
    const desc = parts.pop();

    return [parts.join(' '), desc];
  };
  const forms = Object.values(commands)
    .flatMap(c => [c.help].flat())
    .map(split);

  /* descriptions line up in a column 24 to 48 wide for the arguments; longer
   * arguments that still fit are followed by their description */
  const room = width - column - 2 - Math.max(...forms.map(([, d]) => d.length));
  const beside = Math.max(24, ...forms.map(([a]) => a.length).filter(l => l <= Math.min(room, 48)));
  const fits = (used, desc) => column + used + 2 + desc.length <= width;

  const entry = (n, help) => {
    const [args, desc] = split(help);

    if(!args) return out.push(label(n) + desc);

    const lines = wrap(args, width - column);
    const last = lines.pop();
    const head = lines.length ? pad : label(n);
    /* the common column, else right after the arguments */
    const gap = last.length <= beside && fits(beside, desc) ? beside + 2 - last.length : fits(last.length, desc) ? 2 : 0;

    lines.forEach((l, i) => out.push((i ? pad : label(n)) + syntax(l)));

    if(gap) return out.push(head + syntax(last) + ' '.repeat(gap) + desc);

    out.push(head + syntax(last), pad + '  ' + desc);
  };

  const listed = new Set(Object.values(groups).flat());
  const all = { ...groups, Other: Object.keys(commands).filter(n => !listed.has(n)) };

  for(const [title, names] of Object.entries(all)) {
    const known = names.filter(n => commands[n]);

    if(!known.length) continue;

    out.push('', head(title));
    for(const n of known) for(const h of [commands[n].help].flat()) entry(n, h);
  }

  if(builtins.length) {
    out.push('', head('Shell'));
    for(const [n, desc] of builtins) out.push('  ' + name(n) + ' '.repeat(Math.max(1, column + 2 - n.length)) + desc);
  }

  return out.join('\n').slice(1);
}
