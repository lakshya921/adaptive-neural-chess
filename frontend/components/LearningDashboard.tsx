'use client';

import { useEffect, useState } from 'react';
import { useEngineStore } from '@/hooks/useEngineStore';
import { useSelfPlayStore } from '@/hooks/useSelfPlayStore';
import { useGameStore } from '@/hooks/useGameStore';

export function LearningDashboard() {
  const { getTrainingStats, initTraining, trainStep, trainEpochs, saveModel, loadModel, onTrainingProgress } = useEngineStore();
  const { isRunning, config: spConfig, progress, start, stop, setConfig, runContinuous, stopContinuous } = useSelfPlayStore();
  const { autoTrainEnabled, setAutoTrainEnabled } = useGameStore();
  
  const [stats, setStats] = useState(getTrainingStats());
  const [showSelfPlayConfig, setShowSelfPlayConfig] = useState(false);
  const [continuousEnabled, setContinuousEnabled] = useState(false);

  useEffect(() => {
    initTraining();
    const unsubscribe = onTrainingProgress((data) => {
      if (data.type === 'stats' || data.type === 'progress') {
        setStats(data.payload);
      }
    });
    
    const interval = setInterval(() => {
      setStats(getTrainingStats());
    }, 2000);
    
    return () => {
      unsubscribe();
      clearInterval(interval);
    };
  }, [initTraining, onTrainingProgress, getTrainingStats]);

  const handleTrainNow = () => {
    trainEpochs(10);
  };

  const handleSelfPlay = () => {
    start({ 
      num_games: 20, 
      search_depth: spConfig.search_depth, 
      search_nodes: spConfig.search_nodes 
    });
  };

  const handleContinuousToggle = () => {
    if (continuousEnabled) {
      stopContinuous();
      setContinuousEnabled(false);
    } else {
      runContinuous(15);
      setContinuousEnabled(true);
    }
  };

  const formatNumber = (num: number) => num.toLocaleString();

  return (
    <div className="bg-ui-panel rounded-lg border border-gray-700 p-4 space-y-4">
      <div className="flex items-center justify-between">
        <h2 className="text-lg font-semibold flex items-center gap-2">
          Learning Progress
          <span className="text-xs px-2 py-0.5 bg-gray-700 rounded text-ui-muted">
            v{stats.modelVersion}
          </span>
        </h2>
        {stats.isTraining && (
          <span className="text-xs text-ui-accent animate-pulse flex items-center gap-1">
            <span className="w-2 h-2 rounded-full bg-ui-accent animate-pulse"></span>
            Training
          </span>
        )}
      </div>

      <div className="grid grid-cols-2 gap-3">
        <StatCard label="Games Played" value={formatNumber(stats.bufferSize / 50 || 0)} />
        <StatCard label="Training Examples" value={formatNumber(stats.bufferSize)} />
        <StatCard label="Training Steps" value={formatNumber(stats.steps)} />
        <StatCard label="Self-Play Games" value={formatNumber(progress.examplesGenerated / 50 || 0)} />
        <StatCard label="Model Version" value={stats.modelVersion} />
        <StatCard label="Est. Elo" value={`~${1600 + stats.modelVersion * 50 + Math.min(stats.steps / 100, 200)}`} />
      </div>

      {stats.currentEpoch && stats.totalEpochs && (
        <div className="space-y-2">
          <div className="flex justify-between text-sm">
            <span>Training Epoch {stats.currentEpoch} / {stats.totalEpochs}</span>
            <span>{Math.round((stats.currentEpoch / stats.totalEpochs) * 100)}%</span>
          </div>
          <div className="h-2 bg-gray-800 rounded-full overflow-hidden">
            <div 
              className="h-full bg-ui-accent transition-all duration-300"
              style={{ width: `${(stats.currentEpoch / stats.totalEpochs) * 100}%` }}
            />
          </div>
        </div>
      )}

      {progress.currentPhase !== 'idle' && (
        <div className="space-y-2 p-3 bg-gray-800/50 rounded-lg border border-gray-700">
          <div className="flex justify-between text-sm">
            <span className="text-ui-muted capitalize">{progress.currentPhase}</span>
            <span className="font-mono">
              {progress.currentGame} / {progress.totalGames}
            </span>
          </div>
          <div className="h-2 bg-gray-700 rounded-full overflow-hidden">
            <div 
              className="h-full bg-green-500 transition-all duration-300"
              style={{ width: progress.totalGames > 0 ? `${(progress.currentGame / progress.totalGames) * 100}%` : '0%' }}
            />
          </div>
          <div className="text-xs text-ui-muted">
            Examples generated: {formatNumber(progress.examplesGenerated)}
          </div>
        </div>
      )}

      <div className="pt-2 border-t border-gray-700 space-y-3">
        <div className="flex items-center justify-between">
          <label className="flex items-center gap-2 cursor-pointer">
            <input
              type="checkbox"
              checked={autoTrainEnabled}
              onChange={(e) => setAutoTrainEnabled(e.target.checked)}
              className="w-4 h-4 accent-ui-accent rounded"
            />
            <span className="text-sm">Auto-train after each game</span>
          </label>
        </div>

        <div className="flex gap-2">
          <button
            onClick={handleTrainNow}
            disabled={stats.isTraining}
            className="flex-1 px-3 py-2 text-sm bg-ui-accent text-white rounded hover:opacity-90 disabled:opacity-50 transition-opacity"
          >
            Train Now (10 epochs)
          </button>
          <button
            onClick={handleSelfPlay}
            disabled={isRunning}
            className="flex-1 px-3 py-2 text-sm bg-green-600 text-white rounded hover:opacity-90 disabled:opacity-50 transition-opacity"
          >
            {isRunning ? 'Self-Play Running...' : 'Self-Play (20 games)'}
          </button>
        </div>

        <button
          onClick={handleContinuousToggle}
          className={`w-full px-3 py-2 text-sm rounded transition-colors ${
            continuousEnabled
              ? 'bg-red-600 text-white hover:bg-red-700'
              : 'bg-gray-700 text-white hover:bg-gray-600'
          }`}
        >
          {continuousEnabled ? 'Stop Continuous Learning' : 'Start Continuous Learning (every 15 min)'}
        </button>

        <details className="group">
          <summary className="cursor-pointer text-sm text-ui-muted flex items-center justify-between">
            Self-Play Settings
            <span className="transition-transform group-open:rotate-90">▶</span>
          </summary>
          <div className="mt-3 space-y-3 text-sm">
            <ConfigInput label="Games per session" type="number" value={+spConfig.num_games} onChange={(v) => setConfig({ num_games: v })} />
            <ConfigInput label="Search Depth" type="number" value={+spConfig.search_depth} onChange={(v) => setConfig({ search_depth: v })} />
            <ConfigInput label="Search Nodes" type="number" value={+spConfig.search_nodes} onChange={(v) => setConfig({ search_nodes: v })} />
          </div>
        </details>

        <div className="flex gap-2 pt-2 border-t border-gray-700">
          <button
            onClick={() => saveModel()}
            className="flex-1 px-3 py-2 text-sm bg-gray-700 text-white rounded hover:bg-gray-600 transition-colors"
          >
            Export Model
          </button>
          <button
            onClick={() => loadModel(`model_v${stats.modelVersion}.bin`)}
            className="flex-1 px-3 py-2 text-sm bg-gray-700 text-white rounded hover:bg-gray-600 transition-colors"
          >
            Reload Model
          </button>
        </div>
      </div>
    </div>
  );
}

function StatCard({ label, value }: { label: string; value: string | number }) {
  return (
    <div className="bg-gray-800/50 rounded-lg p-3">
      <p className="text-xs text-ui-muted uppercase tracking-wider">{label}</p>
      <p className="text-xl font-mono font-bold mt-1">{value}</p>
    </div>
  );
}

function ConfigInput({ label, type, value, onChange, step }: { 
  label: string; 
  type: string; 
  value: string | number; 
  onChange: (v: number) => void;
  step?: number;
}) {
  const numValue = typeof value === 'string' ? parseFloat(value) : value;
  return (
    <div className="flex items-center justify-between">
      <label className="text-ui-muted">{label}</label>
      <input
        type={type}
        value={numValue}
        onChange={(e) => onChange(step ? parseFloat(e.target.value) : parseInt(e.target.value))}
        step={step}
        className="w-24 px-2 py-1 text-sm bg-gray-800 border border-gray-700 rounded text-ui-text focus:border-ui-accent focus:outline-none"
      />
    </div>
  );
}