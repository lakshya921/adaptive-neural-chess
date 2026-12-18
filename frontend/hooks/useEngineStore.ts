import { create } from 'zustand';
import type { TrainingExample, TrainingStats, TrainingConfig, SelfPlayConfig } from '@/types/training';

interface EmscriptenModule {
  Board: new (fen?: string) => any;
  Engine: new () => any;
  Training: new () => any;
  uciToMove: (uci: string) => any;
  moveToUci: (move: any) => string;
}

interface EngineModule extends EmscriptenModule {
  Board: new (fen?: string) => any;
  Engine: new () => any;
  Training: new () => any;
  uciToMove: (uci: string) => any;
  moveToUci: (move: any) => string;
}

interface EngineState {
  module: EngineModule | null;
  engine: any | null;
  board: any | null;
  initialized: boolean;
  initializing: boolean;
  error: string | null;
  
  trainingWorker: Worker | null;
  trainingStats: TrainingStats;
  trainingCallbacks: Map<string, (data: any) => void>;
  
  initialize: () => Promise<void>;
  newGame: (fen?: string) => void;
  makeMove: (uci: string) => boolean;
  getBestMove: (depth?: number, movetime?: number) => Promise<string>;
  getLegalMoves: () => string[];
  getBoardState: () => any;
  evaluatePosition: () => number;
  stopEngine: () => void;
  setOption: (name: string, value: string) => void;
  
  initTraining: (config?: Partial<TrainingConfig & SelfPlayConfig>) => Promise<void>;
  addTrainingExample: (example: TrainingExample) => void;
  trainStep: () => void;
  trainEpochs: (epochs: number) => void;
  startSelfPlay: (config?: Partial<SelfPlayConfig>) => void;
  getTrainingStats: () => TrainingStats;
  onTrainingProgress: (callback: (data: any) => void) => () => void;
  saveModel: (path?: string) => void;
  loadModel: (path: string) => void;
  hotReloadModel: () => Promise<void>;
}

function createTrainingWorker(): Worker {
  if (typeof window === 'undefined') {
    return {} as Worker;
  }
  const worker = new Worker(
    new URL('../src/workers/training.worker.ts', import.meta.url),
    { type: 'module' }
  );
  return worker;
}

export const useEngineStore = create<EngineState>((set, get) => ({
  module: null,
  engine: null,
  board: null,
  initialized: false,
  initializing: false,
  error: null,
  
  trainingWorker: null,
  trainingStats: {
    bufferSize: 0,
    steps: 0,
    modelVersion: 0,
    isTraining: false,
    lastUpdate: Date.now(),
  },
  trainingCallbacks: new Map(),

  initialize: async () => {
    if (get().initialized || get().initializing) return;

    set({ initializing: true, error: null });

    try {
      const { loadChessEngine } = await import('@/lib/chess_engine');
      const mod = await loadChessEngine() as unknown as EngineModule;

      const engine = new mod.Engine();
      const board = new mod.Board();

      engine.setOption('UseNNUE', 'true');
      engine.setOption('Hash', '32');
      engine.setOption('SkillLevel', '20');

      set({
        module: mod,
        engine,
        board,
        initialized: true,
        initializing: false,
      });
    } catch (e) {
      console.error('Failed to initialize engine:', e);
      set({ error: String(e), initializing: false });
    }
  },

  newGame: (fen) => {
    const { board, engine } = get();
    if (!board || !engine) return;

    board.reset();
    if (fen) board.setFen(fen);
    engine.setPosition(board.getFen());
  },

  makeMove: (uci) => {
    const { board, engine, module } = get();
    if (!board || !engine || !module) return false;

    const move = module.uciToMove(uci);
    const success = board.makeMove(move);
    if (success) {
      engine.setPosition(board.getFen());
    }
    return success;
  },

  getBestMove: async (depth = 15, movetime = 0) => {
    const { engine } = get();
    if (!engine) return '';

    return new Promise((resolve) => {
      let resolved = false;
      const checkDone = () => {
        const info = engine.getInfo();
        if (info.best_move && !resolved) {
          resolved = true;
          resolve(info.best_move);
        } else if (!resolved) {
          setTimeout(checkDone, 50);
        }
      };
      engine.go(depth, movetime);
      checkDone();
    });
  },

  getLegalMoves: () => {
    const { board } = get();
    if (!board) return [];
    return board.getLegalMoves();
  },

  getBoardState: () => {
    const { board } = get();
    if (!board) return null;
    return board.getBoardState();
  },

  evaluatePosition: () => {
    const { engine } = get();
    if (!engine) return 0;
    return engine.evaluatePosition().score;
  },

  stopEngine: () => {
    const { engine } = get();
    if (engine) engine.stop();
  },

  setOption: (name, value) => {
    const { engine } = get();
    if (engine) engine.setOption(name, value);
  },

  initTraining: async (config) => {
    const { trainingWorker } = get();
    if (trainingWorker) return;

    const worker = createTrainingWorker();
    
    worker.onmessage = (event) => {
      const { type, payload } = event.data;
      const callbacks = get().trainingCallbacks;
      
      switch (type) {
        case 'ready':
          worker.postMessage({ type: 'set_config', payload: config || {} });
          break;
        case 'stats':
          set({ trainingStats: { ...payload, isTraining: false, lastUpdate: Date.now() } });
          break;
        case 'progress':
          set(state => ({ 
            trainingStats: { ...state.trainingStats, ...payload, isTraining: true, lastUpdate: Date.now() } 
          }));
          break;
        case 'model_updated':
          set(state => ({ 
            trainingStats: { ...state.trainingStats, modelVersion: payload.version, lastUpdate: Date.now() } 
          }));
          get().hotReloadModel();
          break;
        case 'self_play_complete':
          set(state => ({ 
            trainingStats: { ...state.trainingStats, isTraining: false, lastUpdate: Date.now() } 
          }));
          break;
        case 'error':
          console.error('Training worker error:', payload);
          set(state => ({ trainingStats: { ...state.trainingStats, isTraining: false } }));
          break;
      }
      
      callbacks.forEach(cb => cb(event.data));
    };

    worker.onerror = (error) => {
      console.error('Training worker error:', error);
    };

    set({ trainingWorker: worker });
    worker.postMessage({ type: 'init', payload: { config } });
  },

  addTrainingExample: (example) => {
    const { trainingWorker } = get();
    if (trainingWorker) {
      const payload = {
        side_to_move: example.side_to_move,
        value_target: example.value_target,
        game_result: example.game_result === 'white' ? 1 : example.game_result === 'black' ? 2 : 3,
        depth: example.depth,
        timestamp: example.timestamp,
        policy_target: Array.from(example.policy_target),
      };
      trainingWorker.postMessage({ type: 'add_example', payload });
    }
  },

  trainStep: () => {
    const { trainingWorker } = get();
    if (trainingWorker) {
      trainingWorker.postMessage({ type: 'train_step' });
    }
  },

  trainEpochs: (epochs) => {
    const { trainingWorker } = get();
    if (trainingWorker) {
      trainingWorker.postMessage({ type: 'train_epochs', payload: { epochs } });
    }
  },

  startSelfPlay: (config) => {
    const { trainingWorker } = get();
    if (trainingWorker) {
      trainingWorker.postMessage({ type: 'self_play', payload: { ...config, num_games: config?.num_games || 20 } });
    }
  },

  getTrainingStats: () => {
    return get().trainingStats;
  },

  onTrainingProgress: (callback) => {
    const id = Math.random().toString(36).slice(2);
    const callbacks = new Map(get().trainingCallbacks);
    callbacks.set(id, callback);
    set({ trainingCallbacks: callbacks });
    return () => {
      const newCallbacks = new Map(get().trainingCallbacks);
      newCallbacks.delete(id);
      set({ trainingCallbacks: newCallbacks });
    };
  },

  saveModel: (path) => {
    const { trainingWorker } = get();
    if (trainingWorker) {
      trainingWorker.postMessage({ type: 'save_model', payload: { path } });
    }
  },

  loadModel: (path) => {
    const { trainingWorker } = get();
    if (trainingWorker) {
      trainingWorker.postMessage({ type: 'load_model', payload: { path } });
    }
  },

  hotReloadModel: async () => {
    const { module, engine, board } = get();
    if (!module || !engine || !board) return;

    const currentFen = board.getFen();
    
    engine.stop();
    
    const newEngine = new module.Engine();
    newEngine.setOption('UseNNUE', 'true');
    newEngine.setOption('Hash', '32');
    newEngine.setOption('SkillLevel', '20');
    
    newEngine.setPosition(currentFen);
    
    set({ engine: newEngine });
    console.log('Model hot-reloaded successfully');
  },
}));

function moveToUci(move: any): string {
  return move;
}