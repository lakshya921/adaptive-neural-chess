'use client';

import { useEffect, useState } from 'react';
import { ChessBoard } from '@/components/ChessBoard';
import { GameInfo } from '@/components/GameInfo';
import { MoveHistory } from '@/components/MoveHistory';
import { EngineControls } from '@/components/EngineControls';
import { LearningDashboard } from '@/components/LearningDashboard';
import { useGameStore } from '@/hooks/useGameStore';
import { useEngineStore } from '@/hooks/useEngineStore';

export default function Home() {
  const [engineReady, setEngineReady] = useState(false);
  const initializeEngine = useEngineStore((state) => state.initialize);
  const { game, board } = useGameStore();

  useEffect(() => {
    const init = async () => {
      await initializeEngine();
      setEngineReady(true);
    };
    init();
  }, [initializeEngine]);

  if (!engineReady) {
    return (
      <div className="flex h-screen items-center justify-center bg-ui-bg">
        <div className="text-center">
          <div className="animate-spin rounded-full h-12 w-12 border-4 border-ui-accent border-t-transparent mx-auto mb-4" />
          <p className="text-ui-text">Initializing Neural Chess Engine...</p>
          <p className="text-ui-muted text-sm mt-2">Loading WebAssembly module</p>
        </div>
      </div>
    );
  }

  return (
    <div className="flex h-screen bg-ui-bg overflow-hidden">
      <div className="flex-1 flex flex-col min-w-0">
        <header className="px-4 py-3 bg-ui-panel border-b border-gray-700 flex items-center justify-between">
          <h1 className="text-xl font-bold text-ui-text">Adaptive Neural Chess</h1>
          <div className="flex items-center gap-4">
            <EngineControls />
          </div>
        </header>

        <main className="flex-1 flex flex-col md:flex-row overflow-hidden">
          <div className="flex-1 flex flex-col items-center justify-center p-4 min-w-0">
            <ChessBoard />
            <GameInfo />
          </div>

          <aside className="w-full md:w-80 lg:w-96 border-l border-gray-700 bg-ui-panel flex flex-col overflow-hidden">
            <div className="flex-1 overflow-y-auto scrollbar-thin p-4">
              <MoveHistory />
            </div>
            <div className="border-t border-gray-700 p-4">
              <LearningDashboard />
            </div>
          </aside>
        </main>
      </div>
    </div>
  );
}