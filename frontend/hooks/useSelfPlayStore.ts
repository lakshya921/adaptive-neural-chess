import { create } from 'zustand';
import type { SelfPlayConfig } from '@/types/training';
import { useEngineStore } from './useEngineStore';

interface SelfPlayState {
  isRunning: boolean;
  config: SelfPlayConfig;
  progress: {
    currentGame: number;
    totalGames: number;
    examplesGenerated: number;
    currentPhase: 'idle' | 'generating' | 'training';
  };
  
  start: (config?: Partial<SelfPlayConfig>) => void;
  stop: () => void;
  setConfig: (config: Partial<SelfPlayConfig>) => void;
  runContinuous: (intervalMinutes?: number) => void;
  stopContinuous: () => void;
}

const defaultConfig: SelfPlayConfig = {
  num_games: 20,
  max_moves: 200,
  temperature: 1.0,
  temp_decay: 0.99,
  temp_decay_moves: 30,
  search_depth: 8,
  search_nodes: 400,
  use_dirichlet: true,
  dirichlet_alpha: 0.3,
  dirichlet_epsilon: 0.25,
};

let continuousInterval: ReturnType<typeof setInterval> | null = null;

export const useSelfPlayStore = create<SelfPlayState>((set, get) => ({
  isRunning: false,
  config: defaultConfig,
  progress: {
    currentGame: 0,
    totalGames: 0,
    examplesGenerated: 0,
    currentPhase: 'idle',
  },

  start: (config) => {
    const { startSelfPlay } = useEngineStore.getState();
    const mergedConfig = { ...get().config, ...config };
    
    set({ 
      isRunning: true, 
      config: mergedConfig,
      progress: { currentGame: 0, totalGames: mergedConfig.num_games, examplesGenerated: 0, currentPhase: 'generating' }
    });
    
    startSelfPlay(mergedConfig);
  },

  stop: () => {
    const { stopEngine } = useEngineStore.getState();
    stopEngine();
    set({ isRunning: false, progress: { ...get().progress, currentPhase: 'idle' } });
  },

  setConfig: (config) => {
    set({ config: { ...get().config, ...config } });
  },

  runContinuous: (intervalMinutes = 30) => {
    if (continuousInterval) return;
    
    const runCycle = () => {
      const { isRunning } = get();
      if (!isRunning) {
        get().start();
      }
    };
    
    runCycle();
    continuousInterval = setInterval(runCycle, intervalMinutes * 60 * 1000);
  },

  stopContinuous: () => {
    if (continuousInterval) {
      clearInterval(continuousInterval);
      continuousInterval = null;
    }
    get().stop();
  },
}));

if (typeof window !== 'undefined') {
  const { onTrainingProgress } = useEngineStore.getState();
  
  const unsubscribe = onTrainingProgress((data) => {
    const { type, payload } = data;
    const selfPlay = useSelfPlayStore.getState();
    
    if (type === 'progress' && payload.selfPlayGame !== undefined) {
      useSelfPlayStore.setState({
        progress: {
          currentGame: payload.selfPlayGame,
          totalGames: payload.total,
          examplesGenerated: payload.examplesGenerated,
          currentPhase: 'generating',
        }
      });
    } else if (type === 'self_play_complete') {
      useSelfPlayStore.setState({
        isRunning: false,
        progress: {
          currentGame: payload.games,
          totalGames: payload.games,
          examplesGenerated: payload.examples,
          currentPhase: 'training',
        }
      });
    } else if (type === 'model_updated') {
      useSelfPlayStore.setState({
        progress: { ...selfPlay.progress, currentPhase: 'idle' }
      });
    }
  });
  
  window.addEventListener('beforeunload', () => unsubscribe());
}