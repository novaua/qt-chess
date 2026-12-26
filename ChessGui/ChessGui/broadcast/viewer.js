// BL-22: draws the state that the server sends after each change (/events). Names and moves only as text.
'use strict';
const byId = id => document.getElementById(id);
const board = byId('board');
let state = null;
let received = 0;      // when it came: the clocks go on from there
let flipped = false;   // the viewer's own choice, over the player's side
let connected = false;

function squareName(index) {   // 0 is a8, as the FEN reads
    return 'abcdefgh'[index % 8] + (8 - Math.floor(index / 8));
}

function drawBoard() {
    const pieces = [];
    for (const c of (state.fen || '8/8/8/8/8/8/8/8').split(' ')[0].replace(/\//g, ''))
        if (c >= '1' && c <= '8')
            pieces.push(...Array(Number(c)).fill(''));
        else
            pieces.push(c);
    const last = state.lastMove || [];
    const squares = pieces.map((piece, i) => {
        const square = document.createElement('div');
        const name = squareName(i);
        if ((i + Math.floor(i / 8)) % 2)
            square.classList.add('dark');
        if (last.includes(name))
            square.classList.add('last');
        if (state.check === name)
            square.classList.add('check');
        if (piece) {
            const image = document.createElement('img');
            const white = piece === piece.toUpperCase();
            image.src = 'piece/' + (white ? 'w' : 'b') + piece.toUpperCase() + '.svg';
            image.alt = '';
            square.append(image);
        }
        if (state.flaggedKing === name) {   // resigned or lost on time, as on the app's board
            square.classList.add('flagged');
            const flag = document.createElement('span');
            flag.className = 'flag';
            square.append(flag);
        }
        return square;
    });
    if (blackBelow())
        squares.reverse();
    board.replaceChildren(...squares);
    board.setAttribute('aria-label', 'Chess board: ' + (state.fen || 'empty'));
}

function blackBelow() { return Boolean(state.blackBelow) !== flipped; }

function drawMoves() {
    const moves = state.moves || [];
    const list = byId('moves');
    const rows = [];
    for (let i = 0; i < moves.length; i += 2) {
        const row = document.createElement('li');
        const cell = (text, name) => {
            const span = document.createElement('span');
            span.textContent = text;
            if (name)
                span.className = name;
            row.append(span);
        };
        cell(i / 2 + 1 + '.', 'n');
        cell(moves[i], state.ply === i + 1 ? 'now' : '');
        cell(moves[i + 1] || '', state.ply === i + 2 ? 'now' : '');
        rows.push(row);
    }
    list.replaceChildren(...rows);
    const now = list.querySelector('.now');
    list.scrollTop = now ? now.parentNode.offsetTop - list.offsetTop - list.clientHeight / 2 : 0;
}

// The game's end: "Game over", who won, how.
function drawResult() {
    const won = { '1-0': 'White won', '0-1': 'Black won', '1/2-1/2': 'Draw' };
    const line = (tag, text) => {
        const element = document.createElement(tag);
        element.textContent = text;
        return element;
    };
    byId('result').replaceChildren(...(state.result
        ? [line('span', 'Game over'), line('strong', won[state.result] || 'Game aborted'),
           line('span', (state.resultText || '').replace(/^(Draw|Game aborted): /, ''))]
        : []));
}

function statusText() {
    if (state.hidden)
        return 'An online game is being played. It is shown here when it is over.';
    if (!state.onBoard)
        return state.result ? 'The last game. Waiting for the next one.' : 'No game on the board.';
    if (state.result)
        return '';   // drawResult
    if (state.replay)
        return 'A replay, move ' + state.ply + ' of ' + (state.moves || []).length;
    return (state.turn === 'white' ? 'White' : 'Black') + ' to move' + (state.check ? ', in check' : '');
}

function clockText(ms) {
    const tenths = Math.max(0, Math.floor(ms / 100));
    const seconds = Math.floor(tenths / 10);
    const two = n => String(n).padStart(2, '0');
    const hours = Math.floor(seconds / 3600);
    return (hours ? hours + ':' : '') + two(Math.floor(seconds / 60) % 60) + ':' + two(seconds % 60)
        + (seconds < 10 ? '.' + tenths % 10 : '');
}

function drawClocks() {
    if (!state)
        return;
    const clock = state.clock;
    for (const [id, white] of [['top', blackBelow()], ['bottom', !blackBelow()]]) {
        const label = byId(id).querySelector('.clock');
        const side = white ? 'white' : 'black';
        const running = Boolean(clock) && clock.running === side;
        const ms = clock ? clock[side + 'Ms'] - (running ? performance.now() - received : 0) : 0;
        label.textContent = clock && connected ? clockText(ms) : '';
        label.classList.toggle('running', running);
    }
}

function draw() {
    drawBoard();
    drawMoves();
    drawResult();
    for (const [id, side] of [['top', blackBelow() ? 'white' : 'black'], ['bottom', blackBelow() ? 'black' : 'white']])
        byId(id).querySelector('.name').textContent = state[side] || '';
    byId('status').textContent = statusText();
    document.title = state.onBoard && !state.hidden ? state.white + ' vs ' + state.black + ' · Chess++' : 'Chess++';
    drawClocks();
}

const events = new EventSource('events');   // it connects again by itself
events.onopen = () => { connected = true; };
events.onmessage = message => {
    state = JSON.parse(message.data);
    received = performance.now();
    draw();
};
events.onerror = () => {
    connected = false;
    byId('status').textContent = 'Not connected. Trying again…';
    drawClocks();
    if (events.readyState === EventSource.CLOSED)
        byId('status').textContent = 'The broadcast is over. Reload to try again.';
};
byId('flip').onclick = () => {
    flipped = !flipped;
    if (state)
        draw();
};
setInterval(drawClocks, 100);
