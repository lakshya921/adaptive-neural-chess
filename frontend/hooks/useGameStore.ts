import { create } from 'zustand';
import { Chess, Square, Move } from 'chess.js';
import { useEngineStore } from './useEngineStore';
import type { TrainingExample } from '@/types/training';

export interface GameState {
  game: Chess;
  board: Chess;
  selectedSquare: Square | null;
  possibleMoves: Square[];
  lastMove: Move | null;
  orientation: 'white' | 'black';
  gameOver: boolean;
  result: string | null;
  moveHistory: Move[];
  engineThinking: boolean;
  promotionPending: { from: Square; to: Square } | null;
  autoTrainEnabled: boolean;
  trainingAfterGame: boolean;

  newGame: (fen?: string) => void;
  makeMove: (move: Move) => boolean;
  undoMove: () => void;
  selectSquare: (square: Square | null) => void;
  setPossibleMoves: (moves: Square[]) => void;
  setOrientation: (orientation: 'white' | 'black') => void;
  setEngineThinking: (thinking: boolean) => void;
  setPromotionPending: (pending: { from: Square; to: Square } | null) => void;
  confirmPromotion: (piece: 'q' | 'r' | 'b' | 'n') => void;
  flipBoard: () => void;
  setAutoTrainEnabled: (enabled: boolean) => void;
  finishGame: (result: GameState['result']) => void;
}

const initialGame = () => new Chess();

export const useGameStore = create<GameState>((set, get) => ({
  game: initialGame(),
  board: initialGame(),
  selectedSquare: null,
  possibleMoves: [],
  lastMove: null,
  orientation: 'white',
  gameOver: false,
  result: null,
  moveHistory: [],
  engineThinking: false,
  promotionPending: null,
  autoTrainEnabled: true,
  trainingAfterGame: false,

  newGame: (fen) => {
    const game = fen ? new Chess(fen) : new Chess();
    set({
      game,
      board: new Chess(game.fen()),
      selectedSquare: null,
      possibleMoves: [],
      lastMove: null,
      gameOver: false,
      result: null,
      moveHistory: [],
      promotionPending: null,
      trainingAfterGame: false,
    });
  },

  makeMove: (move) => {
    const { game, board } = get();
    const result = game.move(move);
    if (!result) return false;

    const newBoard = new Chess(game.fen());
    const isGameOver = game.isGameOver();

    set({
      game,
      board: newBoard,
      lastMove: result,
      moveHistory: [...get().moveHistory, result],
      gameOver: isGameOver,
      result: isGameOver
        ? game.isCheckmate()
          ? game.turn() === 'w'
            ? 'black'
            : 'white'
          : 'draw'
        : null,
      selectedSquare: null,
      possibleMoves: [],
    });

    if (isGameOver && get().autoTrainEnabled) {
      get().finishGame(get().result);
    }

    return true;
  },

  undoMove: () => {
    const { game, moveHistory } = get();
    if (moveHistory.length === 0) return;

    game.undo();
    const newBoard = new Chess(game.fen());

    set({
      game,
      board: newBoard,
      lastMove: moveHistory[moveHistory.length - 2] || null,
      moveHistory: moveHistory.slice(0, -1),
      gameOver: false,
      result: null,
      selectedSquare: null,
      possibleMoves: [],
    });
  },

  selectSquare: (square) => set({ selectedSquare: square }),

  setPossibleMoves: (moves) => set({ possibleMoves: moves }),

  setOrientation: (orientation) => set({ orientation }),

  setEngineThinking: (thinking) => set({ engineThinking: thinking }),

  setPromotionPending: (pending) => set({ promotionPending: pending }),

  confirmPromotion: (piece) => {
    const { promotionPending, game, board, moveHistory } = get();
    if (!promotionPending) return;

    const move = game.move({
      from: promotionPending.from,
      to: promotionPending.to,
      promotion: piece,
    });

    if (move) {
      const newBoard = new Chess(game.fen());
      const isGameOver = game.isGameOver();

      set({
        game,
        board: newBoard,
        lastMove: move,
        moveHistory: [...moveHistory, move],
        gameOver: isGameOver,
        result: isGameOver
          ? game.isCheckmate()
            ? game.turn() === 'w'
              ? 'black'
              : 'white'
            : 'draw'
          : null,
        promotionPending: null,
      });

      if (isGameOver && get().autoTrainEnabled) {
        get().finishGame(get().result);
      }
    }
  },

  flipBoard: () => {
    set((state) => ({
      orientation: state.orientation === 'white' ? 'black' : 'white',
    }));
  },

  setAutoTrainEnabled: (enabled) => set({ autoTrainEnabled: enabled }),

  finishGame: (result) => {
    if (get().trainingAfterGame) return;
    
    set({ trainingAfterGame: true });

    const { moveHistory } = get();
    const { addTrainingExample, initTraining, trainStep, getTrainingStats } = useEngineStore.getState();

    const gameResult = result === 'white' ? 'white' : result === 'black' ? 'black' : 'draw';
    
    let tempBoard = new Chess();
    tempBoard.load('rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1');
    
    for (let i = 0; i < moveHistory.length; i++) {
      const move = moveHistory[i];
      const sideToMove = tempBoard.turn() === 'w' ? 'white' : 'black';
      
      const fen = tempBoard.fen();
      
      const policyTarget = new Float32Array(4672);
      const fromIdx = squareToIndex(move.from as Square);
      const toIdx = squareToIndex(move.to as Square);
      let policyIdx = fromIdx * 64 + toIdx;
      
      if (move.promotion) {
        const promoMap: Record<string, number> = { q: 0, r: 1, b: 2, n: 3 };
        policyIdx += promoMap[move.promotion] * 64 * 64;
      }
      if (policyIdx < 4672) policyTarget[policyIdx] = 1.0;

      let valueTarget = 0;
      if (gameResult === 'white') valueTarget = sideToMove === 'white' ? 1 : -1;
      else if (gameResult === 'black') valueTarget = sideToMove === 'black' ? 1 : -1;

      const example: TrainingExample = {
        position: fen,
        side_to_move: sideToMove,
        policy_target: policyTarget,
        value_target: valueTarget,
        game_result: gameResult as any,
        depth: 12,
        timestamp: Date.now(),
      };

      addTrainingExample(example);

      tempBoard.move(move);
    }

    initTraining().then(() => {
      const stats = getTrainingStats();
      if (stats.bufferSize >= 256) {
        trainStep();
      }
      
      set({ trainingAfterGame: false });
    });
  },
}));

function squareToIndex(sq: string): number {
  const file = sq.charCodeAt(0) - 97;
  const rank = parseInt(sq[1]) - 1;
  return rank * 8 + file;
}