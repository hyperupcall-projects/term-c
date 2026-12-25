// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

// Print test cases with the results of the original JavaScript packages.
//
//   npm ci && node generate.mjs SEED COUNT > cases.txt
//
// Each line is: operation, parameters, input, expected output, separated by
// tabs. Bytes other than printable ASCII are written as \xHH.

import fs from 'node:fs';
import {fileURLToPath} from 'node:url';
import ansiStyles from 'ansi-styles';
import emojiRegex from 'emoji-regex';
import hasAnsi from 'has-ansi';
import sliceAnsi from 'slice-ansi';
import stringWidth from 'string-width';
import stripAnsi from 'strip-ansi';
import wrapAnsi from 'wrap-ansi';

let seed = Number(process.argv[2] ?? 1);
const count = Number(process.argv[3] ?? 60);

// mulberry32
function random() {
	seed = (seed + 0x6D2B79F5) | 0;
	let t = Math.imul(seed ^ (seed >>> 15), 1 | seed);
	t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
	return ((t ^ (t >>> 14)) >>> 0) / 2 ** 32;
}

const integer = n => Math.floor(random() * n);
const pick = list => list[integer(list.length)];

// A virama only follows a consonant here: Unicode 18 changed how it joins the
// next character otherwise (rule GB9c), and Node.js may use older data.
const text = [
	'a', 'b', 'W', '7', '#', '*', '.', 'm', ';', '[', ']', '\\', 'word', 'lorem', 'ipsum', 'supercalifragilistic',
	'é', 'e\u0301', 'ñ', 'α', '±', '…', '─', '中', '文', '日本語', '한', '글', '각', '\u1112\u1161\u11AB', '\u1161', '\u11A8', '\u115F', '\u1160',
	'ｱ', 'ﾞ', 'ﾟ', 'Ａ', 'か\u3099', 'ก', 'ำ', 'ี', 'ກ', 'ຳ', 'क', 'क्', 'ष', 'ि', 'ा', 'க', 'ൺ', 'ব',
	'\u0600', '\u06DD', '\u070F', '\u08E2', '\u{110BD}', '١', 'س', '\u{16D63}', '\u{16D67}', '\u{16D6A}',
	'\u200B', '\u200D', '\u200E', '\u2060', '\uFEFF', '\u00AD', '\u2028', '\u{E0020}', '\u{E007F}',
	'\uFE0E', '\uFE0F', '\u20E3', '1\uFE0F\u20E3', '1\u20E3', '#\uFE0F',
	'😀', '👍', '👍🏽', '🏻', '🏿', '☝', '☝🏽', '☝\uFE0F', '⌚', '⌚\uFE0E', '❤', '❤\uFE0F', '❤\u200D🔥', '©', '™\uFE0F',
	'👩', '👩\u200D👩\u200D👧\u200D👦', '👩🏽\u200D🚀', '🏳\uFE0F\u200D🌈', '🏳\u200D🌈', '🏴\u{E0067}\u{E0062}\u{E0065}\u{E006E}\u{E0067}\u{E007F}', '🫱🏻\u200D🫲🏿',
	'🇺🇸', '🇬🇧', '🇺', '🇸', '🇽🇽', '🀄', '🅰', '🈁',
	'\u0007', '\b', '\u0018', '\u007F', '\u0085', '\r',
];
const spaces = [' ', ' ', ' ', '  ', '\n', '\n', '\r\n', '\t', '\n\n'];
const ESC = '\u001B';
const terminators = ['\u0007', `${ESC}\\`, '\u009C'];

const styleNames = Object.keys(ansiStyles);
const sgr = () => {
	const parameter = () => pick([
		'0', '', '1', '2', '3', '4', '4:3', '7', '9', '22', '23', '24', '27', '31', '32', '39', '44', '49', '53', '55', '58;5;9', '59', '91', '103', '10', '73', '007', ':', '999999999',
		`38;5;${integer(256)}`, `48;2;${integer(256)};${integer(256)};7`, `38:5:${integer(256)}`, '48:2::1:2:3', '58:2:1:2:3', '38', '38;5', '38;2;1;2', '48;7;1', '38:2:1:2', '38;05;010',
	]);
	return pick([`${ESC}[`, `${ESC}[`, `${ESC}[`, '\u009B']) + Array.from({length: pick([1, 1, 1, 2, 3])}, parameter).join(';') + 'm';
};

const sequence = () => pick([
	sgr, sgr, sgr, sgr,
	() => ansiStyles[pick(styleNames)].open,
	() => ansiStyles[pick(styleNames)].close,
	() => `${ESC}]8;${pick(['', 'id=1'])};${pick(['https://example.com', 'http://é.x/;a', 'x'])}${pick(terminators)}`,
	() => `${ESC}]8;;${pick(terminators)}`,
	() => `\u009D8;;${pick(['', 'https://example.com'])}${pick(terminators)}`,
	() => pick([`${ESC}[2K`, `${ESC}[?25l`, `${ESC}[>0;276;0c`, `${ESC}[1 q`, `${ESC}(B`, `${ESC}7`, `${ESC}M`, `${ESC}c`, `${ESC}#8`, `${ESC}\\`, '\u009C', `${ESC}[<1m`]),
	() => pick([`${ESC}]0;title é 中`, `${ESC}P1$r0m`, `${ESC}_apc`, `${ESC}^pm`, `${ESC}Xsos`, `${ESC}ktitle`, '\u0090dcs', '\u009Fapc']) + pick(terminators),
	() => pick([`${ESC}]P1234567`, `${ESC}]PabcdeF`, `${ESC}]R`]) + pick(['', ...terminators]),
	() => pick([ESC, `${ESC}[`, `${ESC}[31`, `${ESC}]`, `${ESC}]8;;http`, `${ESC}P`, `${ESC}[3é`, `${ESC}Q`, '\u009B', '\u009D', '\u0090', `${ESC}(`]),
])();

const string = ({plain = false, breaks = true} = {}) => {
	let result = '';
	for (let left = 1 + integer(14); left > 0; left--) {
		const r = random();
		if (!plain && r < 0.35) {
			result += sequence();
		} else if (r < 0.55) {
			const space = pick(spaces);
			result += breaks ? space : ' ';
		} else {
			result += pick(text);
		}
	}

	return result.toWellFormed();
};

const escape = value => {
	let result = '';
	for (const byte of Buffer.from(value)) {
		result += byte >= 0x20 && byte <= 0x7E && byte !== 0x5C ? String.fromCharCode(byte) : `\\x${byte.toString(16).padStart(2, '0')}`;
	}

	return result;
};

const emit = (operation, parameters, input, output) => {
	console.log([operation, parameters, escape(input), escape(String(output))].join('\t'));
};

const byteLength = value => Buffer.byteLength(value);

function emoji(input) {
	return [...input.matchAll(emojiRegex())].map(match => `${byteLength(input.slice(0, match.index))}+${byteLength(match[0])}`).join(' ');
}

// The detection modules look at the process when they are loaded, so evaluate
// them again for each simulated process.
const load = name => fs.readFileSync(fileURLToPath(import.meta.resolve(name)), 'utf8')
	.replaceAll(/^import .*$/gm, '')
	.replaceAll(/^export default /gm, 'void ')
	.replaceAll(/^export /gm, '');
const flagSource = fs.readFileSync(fileURLToPath(import.meta.resolve('has-flag')), 'utf8').replaceAll(/^import .*$/gm, '').replace('export default ', '');
const colorModule = new Function('process', 'os', 'tty', `${load('supports-color')}; return createSupportsColor;`);
const hyperlinkModule = new Function('process', 'createSupportsColor', `${flagSource}; ${load('supports-hyperlinks')}; return createSupportsHyperlinks;`);

function detect(env, argv, isTTY) {
	const stream = {isTTY};
	const process = {env, argv, platform: 'linux', stdout: stream, stderr: stream};
	const createSupportsColor = colorModule(process, {}, {isatty: () => isTTY});
	const color = createSupportsColor(stream);
	return [color ? color.level : 0, Number(hyperlinkModule(process, createSupportsColor)(stream))];
}

const environment = {
	TERM: ['xterm', 'xterm-256color', 'XTERM-256', 'dumb', 'screen', 'vt100', 'linux', 'xterm-kitty', 'xterm-ghostty', 'wezterm', 'alacritty', 'foo', 'my-color', ''],
	COLORTERM: ['truecolor', '24bit', ''],
	TERM_PROGRAM: ['iTerm.app', 'Apple_Terminal', 'WezTerm', 'vscode', 'ghostty', 'zed', 'Orca', 'WarpTerminal', 'tmux', ''],
	TERM_PROGRAM_VERSION: ['3.0.10', '3.1.0', '3.4', '4', '2.9', '1.72.0', '1.71.2', '1.9', '20200620-160318-e00b076c', '20200101-1', '0-unstable-2025-01-01', '0-unstable-2020-01-01', ''],
	VTE_VERSION: ['0.50.0', '0.51.1', '5002', '4601', '526', '1.0', ''],
	FORCE_COLOR: ['', '0', '1', '2', '3', '9', '007', 'true', 'false', 'yes', '1.5'],
	FORCE_HYPERLINK: ['', '0', '1', 'true', '00', '0abc', ' 0', '-0'],
	CI: ['true', ''],
	CI_NAME: ['codeship', 'other'],
	GITHUB_ACTIONS: ['true'],
	TRAVIS: ['1'],
	NETLIFY: ['true', ''],
	TEAMCITY_VERSION: ['9.1.5 (build 1)', '9.0.5 (build 1)', '10.0', '8.1', '9.10.', '9.01.', ''],
	TF_BUILD: ['True'],
	AGENT_NAME: ['Agent'],
	WT_SESSION: ['x', ''],
	CURSOR_TRACE_ID: ['x', ''],
};
const flags = ['--no-color', '--no-colors', '--color=false', '--color=never', '--color', '--colors', '--color=true', '--color=always', '--color=16m', '--color=full', '--color=truecolor', '--color=256', '--no-hyperlink', '--hyperlink=never', '--hyperlink=true', '--hyperlink=always', '--', '--other'];
const likelihood = {TERM: 0.8, COLORTERM: 0.2, TERM_PROGRAM: 0.5, TERM_PROGRAM_VERSION: 0.7, VTE_VERSION: 0.3, FORCE_COLOR: 0.15, FORCE_HYPERLINK: 0.1};

for (let index = 0; index < count; index++) {
	const input = string();
	emit('has', '', input, Number(hasAnsi(input)));
	emit('strip', '', input, stripAnsi(input));

	const measured = string();
	// Strip here, as string-width does not if all sequences are 8-bit OSC ones.
	emit('width', '0', measured, stringWidth(stripAnsi(measured), {countAnsiEscapeCodes: true}));
	emit('width', '1', measured, stringWidth(stripAnsi(measured), {countAnsiEscapeCodes: true, ambiguousIsNarrow: false}));
	emit('width', '2', measured, stringWidth(measured, {countAnsiEscapeCodes: true}));

	for (const breaks of [true, false]) {
		const sliced = string({breaks});
		const start = integer(8);
		const end = random() < 0.2 ? undefined : start + integer(10);
		emit('slice', `${start} ${end ?? -1}`, sliced, sliceAnsi(sliced, start, end));
	}

	for (let bits = 0; bits < 8; bits++) {
		// termc does not normalize the text, so use text that already is.
		const wrapped = (string() + string() + string()).normalize();
		const columns = 1 + integer(12);
		emit('wrap', `${columns} ${bits}`, wrapped, wrapAnsi(wrapped, columns, {hard: Boolean(bits & 1), wordWrap: !(bits & 2), trim: !(bits & 4)}));
	}

	// emoji-regex takes in a redundant VS16 after some characters only; see the README.
	const emojis = string({plain: true}).replaceAll(/(?<=\p{Emoji_Presentation})\uFE0F/gu, '');
	emit('emoji', '', emojis, emoji(emojis));

	const env = {};
	for (const [name, values] of Object.entries(environment)) {
		if (random() < (likelihood[name] ?? 0.07)) {
			env[name] = pick(values);
		}
	}

	const argv = Array.from({length: random() < 0.3 ? 1 + integer(3) : 0}, () => pick(flags));
	const isTTY = random() < 0.85;
	emit('detect', `${Number(isTTY)} ${argv.join(' ')}`, Object.entries(env).map(pair => pair.join('=')).join('\n'), detect(env, ['node', 'x', ...argv], isTTY).join(' '));
}
