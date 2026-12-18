'use client';

import { useGameStore } from '@/hooks/useGameStore';
import { useEngineStore } from '@/hooks/useEngineStore';

export function GameInfo() {
  const { game, board, result, engineThinking } = useGameStore();
  const { evaluatePosition } = useEngineStore();

  const evaluation = evaluatePosition();
  const evalPawns = (evaluation / 100).toFixed(2);
  const turn = game.turn() === 'w' ? 'White' : 'Black';

  const status = result
    ? result === 'draw'
      ? 'Game Drawn'
      : `${result === 'white' ? 'White' : 'Black'} Wins!`
    : game.isCheck()
    ? `${turn} in Check`
    : `${turn} to Move`;

  return (
    <div className="bg-ui-panel rounded-lg border border-gray-700 p-4 space-y-4">
      <div className="flex items-center justify-between">
        <h2 className="text-lg font-semibold">Game Status</h2>
        {engineThinking && (
          <span className="text-xs text-ui-accent animate-pulse">Thinking...</span>
        )}
      </div>

      <div className="space-y-2">
        <div className="flex justify-between text-sm">
          <span className="text-ui-muted">Status</span>
          <span className="font-mono">{status}</span>
        </div>
        <div className="flex justify-between text-sm">
          <span className="text-ui-muted">Turn</span>
          <span className="font-mono">{turn}</span>
        </div>
        <div className="flex justify-between text-sm">
          <span className="text-ui-muted">Evaluation</span>
          <span className="font-mono">
            {evalPawns.startsWith('-') ? '' : '+'}{evalPawns}
          </span>
        </div>
        <div className="flex justify-between text-sm">
          <span className="text-ui-muted">FEN</span>
          <span className="font-mono text-xs truncate max-w-[200px]">{board.fen()}</span>
        </div>
      </div>

      <div className="h-4 bg-gray-800 rounded overflow-hidden relative">
        <div
          className="h-full bg-ui-accent rounded"
          style={{ height: `${Math.max(0, Math.min(100, 50 + evaluation / 20))}%` }}
        />
        <div className="absolute inset-0 flex items-center justify-center text-xs font-mono text-white mix-blend-difference">
          {evalPawns}
        </div>
      </div>

      <div className="flex gap-2">
        <button
          onClick={() => navigator.clipboard.writeText(board.pgn())}
          className="flex-1 px-3 py-2 text-sm bg-ui-accent text-white rounded hover:opacity-90 transition-opacity"
        >
          Copy PGN
        </button>
        <button
          onClick={() => navigator.clipboard.writeText(board.fen())}
          className="flex-1 px-3 py-2 text-sm bg-gray-700 text-white rounded hover:bg-gray-600 transition-colors"
        >
          Copy FEN
        </button>
      </div>
    </div>
  );
}