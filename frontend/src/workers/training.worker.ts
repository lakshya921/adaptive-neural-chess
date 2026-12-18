/// <reference lib="webworker" />

import type { TrainingExample, TrainingConfig, SelfPlayConfig } from '@/types/training';

interface WorkerMessage {
  type: 'init' | 'add_example' | 'train_step' | 'train_epochs' | 'self_play' | 'get_stats' | 'save_model' | 'load_model' | 'set_config' | 'set_self_play_config';
  payload?: any;
}

interface WorkerResponse {
  type: 'stats' | 'progress' | 'model_updated' | 'error' | 'ready' | 'self_play_complete';
  payload?: any;
}

let training: any = null;
let module: any = null;

async function initModule() {
  if (module) return;
  
  const chessEngineUrl = '/chess_engine.js';
  const response = await fetch(chessEngineUrl);
  const scriptText = await response.text();
  
  const ModuleFactory = new Function(scriptText + '; return Module;')();
  module = await ModuleFactory({
    locateFile: (path: string) => `/${path}`,
  });
  
  training = new module.Training();
}

function postMessage(response: WorkerResponse) {
  (self as unknown as Worker).postMessage(response);
}

async function handleMessage(event: MessageEvent<WorkerMessage>) {
  const { type, payload } = event.data;
  
  try {
    switch (type) {
      case 'init': {
        await initModule();
        if (payload?.config) {
          training.set_self_play_config(payload.config);
        }
        postMessage({ type: 'ready' });
        break;
      }
      
      case 'set_config': {
        if (training) training.set_self_play_config(payload);
        break;
      }
      
      case 'add_example': {
        if (!training) await initModule();
        training.add_example(payload);
        postMessage({ type: 'stats', payload: getStats() });
        break;
      }
      
      case 'train_step': {
        if (!training) await initModule();
        training.train_step();
        postMessage({ type: 'progress', payload: { steps: training.training_steps(), bufferSize: training.buffer_size() } });
        postMessage({ type: 'stats', payload: getStats() });
        break;
      }
      
      case 'train_epochs': {
        if (!training) await initModule();
        const epochs = payload?.epochs || 10;
        training.train_epochs(epochs);
        postMessage({ type: 'model_updated', payload: { version: getModelVersion() } });
        postMessage({ type: 'stats', payload: getStats() });
        break;
      }
      
      case 'self_play': {
        if (!training) await initModule();
        const numGames = payload?.num_games || 20;
        const config = payload?.config || {};
        
        if (Object.keys(config).length > 0) {
          training.set_self_play_config(config);
        }
        
        const result = training.self_play(numGames);
        
        postMessage({ type: 'self_play_complete', payload: { games: numGames, examples: result.length } });
        postMessage({ type: 'stats', payload: getStats() });
        break;
      }
      
      case 'get_stats': {
        if (!training) await initModule();
        postMessage({ type: 'stats', payload: getStats() });
        break;
      }
      
      case 'save_model': {
        if (!training) await initModule();
        const path = payload?.path || `model_v${getModelVersion()}.bin`;
        training.save_checkpoint(path);
        postMessage({ type: 'stats', payload: getStats() });
        break;
      }
      
      case 'load_model': {
        if (!training) await initModule();
        const path = payload?.path;
        if (path) training.load_checkpoint(path);
        postMessage({ type: 'model_updated', payload: { version: getModelVersion() } });
        postMessage({ type: 'stats', payload: getStats() });
        break;
      }
    }
  } catch (error) {
    postMessage({ type: 'error', payload: String(error) });
  }
}

function getStats() {
  if (!training) return { bufferSize: 0, steps: 0, modelVersion: 0 };
  const stats = training.get_stats();
  return {
    bufferSize: stats.bufferSize,
    steps: stats.trainingSteps,
    modelVersion: stats.modelVersion,
  };
}

function getModelVersion() {
  if (!training) return 1;
  return Math.floor((training.training_steps() || 0) / 1000) + 1;
}

(self as unknown as Worker).onmessage = handleMessage;

export {};