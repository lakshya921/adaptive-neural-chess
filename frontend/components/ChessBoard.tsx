'use client';

import { useEffect, useRef, useState } from 'react';
import { useGameStore } from '@/hooks/useGameStore';
import { useEngineStore } from '@/hooks/useEngineStore';
import { Square, Move } from 'chess.js';

const PIECE_UNICODE: Record<string, Record<string, string>> = {
  w: { p: '♙', n: '♘', b: '♗', r: '♖', q: '♕', k: '♔' },
  b: { p: '♟', n: '♞', b: '♝', r: '♜', q: '♛', k: '♚' },
};

const FILES = ['a', 'b', 'c', 'd', 'e', 'f', 'g', 'h'];
const RANKS = ['1', '2', '3', '4', '5', '6', '7', '8'];

export function ChessBoard() {
  const {
    game,
    board,
    selectedSquare,
    possibleMoves,
    lastMove,
    orientation,
    engineThinking,
    promotionPending,
    makeMove,
    selectSquare,
    setPossibleMoves,
    setOrientation,
    confirmPromotion,
    flipBoard,
  } = useGameStore();

  const { getBestMove, stopEngine } = useEngineStore();
  const boardRef = useRef<HTMLDivElement>(null);
  const [draggedPiece, setDraggedPiece] = useState<{ square: Square; piece: string } | null>(null);
  const [dragPosition, setDragPosition] = useState<{ x: number; y: number } | null>(null);
  const isEngineTurn = useRef(false);

  useEffect(() => {
    if (game.turn() === 'b' && !game.isGameOver() && !engineThinking && !promotionPending && !isEngineTurn.current) {
      isEngineTurn.current = true;
      makeEngineMove();
    }
  }, [game.turn(), game.isGameOver(), engineThinking, promotionPending]);

  const makeEngineMove = async () => {
    if (engineThinking) {
      isEngineTurn.current = false;
      return;
    }

    try {
      const moveUci = await getBestMove(12, 3000);
      if (moveUci) {
        const from = moveUci.slice(0, 2) as Square;
        const to = moveUci.slice(2, 4) as Square;
        const promotion = moveUci.length === 5 ? moveUci[4] : undefined;

        const move = board.move({ from, to, promotion: promotion as any });
        if (move) {
          makeMove(move);
        }
      }
    } catch (error) {
      console.error('Engine move failed:', error);
    } finally {
      isEngineTurn.current = false;
    }
  };

  const getPieceAt = (square: Square): string | null => {
    const piece = board.get(square);
    if (!piece) return null;
    return PIECE_UNICODE[piece.color][piece.type];
  };

  const squareColor = (file: number, rank: number): 'light' | 'dark' => {
    return (file + rank) % 2 === 0 ? 'light' : 'dark';
  };

  const isSquareHighlighted = (square: Square): boolean => {
    return possibleMoves.includes(square);
  };

  const isLastMoveSquare = (square: Square): boolean => {
    return lastMove ? square === lastMove.from || square === lastMove.to : false;
  };

  const isKingInCheck = (square: Square): boolean => {
    const piece = board.get(square);
    return piece?.type === 'k' && board.isCheck();
  };

  const handleSquareClick = (square: Square) => {
    if (promotionPending || game.turn() !== 'w') return;

    const piece = board.get(square);
    const currentTurn = game.turn();

    if (selectedSquare) {
      if (selectedSquare === square) {
        selectSquare(null);
        setPossibleMoves([]);
        return;
      }

      const move = board.move({
        from: selectedSquare,
        to: square,
        promotion: undefined,
      });

      if (move) {
        if (move.flags.includes('p') && (square[1] === '8' || square[1] === '1')) {
          // Promotion handled separately
        } else {
          makeMove(move);
        }
        selectSquare(null);
        setPossibleMoves([]);
      } else {
        if (piece && piece.color === currentTurn) {
          selectSquare(square);
          const moves = board.moves({ square, verbose: true });
          setPossibleMoves(moves.map((m) => m.to as Square));
        } else {
          selectSquare(null);
          setPossibleMoves([]);
        }
      }
    } else {
      if (piece && piece.color === currentTurn) {
        selectSquare(square);
        const moves = board.moves({ square, verbose: true });
        setPossibleMoves(moves.map((m) => m.to as Square));
      }
    }
  };

  const handleDragStart = (e: React.DragEvent<HTMLDivElement>, square: Square) => {
    if (promotionPending || game.turn() !== 'w') return;

    const piece = board.get(square);
    if (!piece || piece.color !== 'w') return;

    e.dataTransfer.effectAllowed = 'move';
    setDraggedPiece({ square, piece: PIECE_UNICODE[piece.color][piece.type] });

    const moves = board.moves({ square, verbose: true });
    setPossibleMoves(moves.map((m) => m.to as Square));
    selectSquare(square);
  };

  const handleDragOver = (e: React.DragEvent<HTMLDivElement>) => {
    e.preventDefault();
    e.dataTransfer.dropEffect = 'move';
    
    const rect = e.currentTarget.getBoundingClientRect();
    setDragPosition({ x: e.clientX - rect.left, y: e.clientY - rect.top });
  };

  const handleDrop = (e: React.DragEvent<HTMLDivElement>, targetSquare: Square) => {
    e.preventDefault();
    if (!draggedPiece) return;

    const { square: fromSquare } = draggedPiece;
    if (fromSquare === targetSquare) {
      setDraggedPiece(null);
      setPossibleMoves([]);
      selectSquare(null);
      return;
    }

    const move = board.move({ from: fromSquare, to: targetSquare });
    if (move) {
      makeMove(move);
    }

    setDraggedPiece(null);
    setPossibleMoves([]);
    selectSquare(null);
  };

  const handleDragEnd = () => {
    setDraggedPiece(null);
    setDragPosition(null);
  };

  const squares = orientation === 'white'
    ? RANKS.flatMap((rank) => FILES.map((file) => `${file}${rank}` as Square))
    : RANKS.slice().reverse().flatMap((rank) => FILES.slice().reverse().map((file) => `${file}${rank}` as Square));

  return (
    <div className="relative flex flex-col items-center">
      <div className="flex items-center gap-2 mb-2">
        <button
          onClick={flipBoard}
          className="px-3 py-1 text-sm bg-ui-panel border border-gray-700 rounded hover:bg-gray-700 transition-colors"
        >
          Flip Board
        </button>
        {engineThinking && (
          <span className="text-ui-accent animate-pulse text-sm flex items-center gap-1">
            <span className="w-2 h-2 rounded-full bg-ui-accent animate-pulse"></span>
            Engine thinking...
          </span>
        )}
      </div>

      <div
        ref={boardRef}
        className="relative grid grid-cols-8 grid-rows-8 w-80 h-80 md:w-96 md:h-96 lg:w-[480px] lg:h-[480px] border-4 border-gray-800 rounded-lg overflow-hidden bg-gray-900"
        onDragOver={handleDragOver}
        onDragEnd={handleDragEnd}
      >
        {squares.map((square, index) => {
          const file = FILES.indexOf(square[0]);
          const rank = RANKS.indexOf(square[1]);
          const color = squareColor(
            orientation === 'white' ? file : 7 - file,
            orientation === 'white' ? 7 - rank : rank
          );

          const piece = getPieceAt(square);
          const isSelected = selectedSquare === square;
          const isHighlighted = isSquareHighlighted(square);
          const isLastMove = isLastMoveSquare(square);
          const isCheck = isKingInCheck(square);
          const isDragged = draggedPiece?.square === square;

          return (
            <div
              key={square}
              className={`square relative flex items-center justify-center cursor-pointer ${
                color === 'light' ? 'bg-board-light' : 'bg-board-dark'
              } ${isSelected ? 'ring-2 ring-ui-accent' : ''} ${isLastMove ? 'bg-board-lastMove' : ''} ${
                isCheck ? 'bg-board-check' : ''
              }`}
              onClick={() => handleSquareClick(square)}
              onDragOver={handleDragOver}
              onDrop={(e) => handleDrop(e, square)}
              onDragStart={(e) => handleDragStart(e, square)}
              draggable={!promotionPending && game.turn() === 'w'}
            >
              {isHighlighted && (
                <div className="absolute w-3 h-3 rounded-full bg-board-possibleMove pointer-events-none" />
              )}
              {piece && !isDragged && (
                <span
                  className={`chess-piece text-4xl md:text-5xl lg:text-6xl select-none ${isSelected ? 'moving' : ''}`}
                  style={{
                    color: piece === piece.toUpperCase() ? '#fff' : '#000',
                    textShadow: piece === piece.toUpperCase() ? '0 0 2px #000' : '0 0 2px #fff',
                  }}
                >
                  {piece}
                </span>
              )}
              {index < 8 && (
                <div className="absolute bottom-1 right-1 text-xs text-gray-500">
                  {orientation === 'white' ? FILES[file] : FILES[7 - file]}
                </div>
              )}
              {file === 0 && (
                <div className="absolute top-1 left-1 text-xs text-gray-500">
                  {orientation === 'white' ? RANKS[7 - rank] : RANKS[rank]}
                </div>
              )}
            </div>
          );
        })}

        {draggedPiece && dragPosition && (
          <div
            className="fixed pointer-events-none z-50 chess-piece moving text-5xl"
            style={{
              left: dragPosition.x - 32,
              top: dragPosition.y - 32,
              color: '#fff',
              textShadow: '0 0 4px #000',
            }}
          >
            {draggedPiece.piece}
          </div>
        )}
      </div>

      {promotionPending && (
        <div className="promotion-dialog fixed inset-0 bg-black/50 flex items-center justify-center z-50">
          <div className="bg-ui-panel p-4 rounded-lg flex gap-2 border border-gray-700">
            {['q', 'r', 'b', 'n'].map((piece) => (
              <button
                key={piece}
                onClick={() => confirmPromotion(piece as 'q' | 'r' | 'b' | 'n')}
                className="w-14 h-14 bg-gray-800 rounded flex items-center justify-center text-3xl hover:bg-gray-700 transition-colors"
              >
                {PIECE_UNICODE['w'][piece]}
              </button>
            ))}
          </div>
        </div>
      )}
    </div>
  );
}