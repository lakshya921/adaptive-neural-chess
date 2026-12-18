'use client';

import { useGameStore } from '@/hooks/useGameStore';
import { Move } from 'chess.js';

export function MoveHistory() {
  const { moveHistory, game, undoMove } = useGameStore();

  const formatMove = (move: Move, moveNumber: number, isWhite: boolean) => {
    const san = move.san;
    return `${moveNumber}.${isWhite ? '' : '...'} ${san}`;
  };

  const moves = moveHistory;
  const groupedMoves: string[] = [];

  for (let i = 0; i < moves.length; i += 2) {
    const moveNumber = Math.floor(i / 2) + 1;
    const whiteMove = moves[i];
    const blackMove = moves[i + 1];

    let line = `${moveNumber}. ${whiteMove.san}`;
    if (blackMove) line += ` ${blackMove.san}`;
    groupedMoves.push(line);
  }

  return (
    <div className="space-y-2">
      <div className="flex items-center justify-between mb-3">
        <h2 className="text-lg font-semibold">Move History</h2>
        {moveHistory.length > 0 && (
          <button
            onClick={undoMove}
            className="px-2 py-1 text-xs bg-gray-700 text-white rounded hover:bg-gray-600 transition-colors"
          >
            Undo
          </button>
        )}
      </div>

      {groupedMoves.length === 0 ? (
        <p className="text-ui-muted text-sm text-center py-8">No moves yet</p>
      ) : (
        <div className="space-y-1 max-h-[300px] overflow-y-auto scrollbar-thin">
          {groupedMoves.map((move, index) => (
            <div
              key={index}
              className="px-2 py-1 text-sm font-mono text-ui-text hover:bg-gray-700 rounded cursor-pointer transition-colors"
            >
              {move}
            </div>
          ))}
        </div>
      )}
    </div>
  );
}