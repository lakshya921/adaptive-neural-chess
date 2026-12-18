let Module: any = null;
let initialized = false;

export async function loadChessEngine(): Promise<any> {
  if (initialized && Module) return Module;

  if (typeof window === 'undefined') {
    throw new Error('Chess engine can only be loaded in browser');
  }

  return new Promise((resolve, reject) => {
    const script = document.createElement('script');
    script.src = '/chess_engine.js';
    script.async = true;
    script.onload = () => {
      const checkModule = setInterval(() => {
        if (window.ChessEngine) {
          clearInterval(checkModule);
          window.ChessEngine().then((mod: any) => {
            Module = mod;
            initialized = true;
            resolve(mod);
          }).catch(reject);
        }
      }, 50);
    };
    script.onerror = () => reject(new Error('Failed to load chess_engine.js'));
    document.head.appendChild(script);
  });
}

export function getModule() {
  return Module;
}

export function isInitialized() {
  return initialized;
}

export async function loadTrainingWorker(): Promise<Worker> {
  if (typeof window === 'undefined') {
    return {} as Worker;
  }
  const worker = new Worker(
    new URL('../src/workers/training.worker.ts', import.meta.url),
    { type: 'module' }
  );
  
  return new Promise((resolve, reject) => {
    const timeout = setTimeout(() => reject(new Error('Worker init timeout')), 10000);
    
    worker.onmessage = (event) => {
      if (event.data.type === 'ready') {
        clearTimeout(timeout);
        resolve(worker);
      }
    };
    
    worker.onerror = (error) => {
      clearTimeout(timeout);
      reject(error);
    };
  });
}