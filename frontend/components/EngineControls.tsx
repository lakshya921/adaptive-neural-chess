'use client';

import { useState } from 'react';
import { useEngineStore } from '@/hooks/useEngineStore';
import { useGameStore } from '@/hooks/useGameStore';

export function EngineControls() {
  const { setOption, stopEngine, engine, initialized } = useEngineStore();
  const { newGame, game } = useGameStore();
  const [skillLevel, setSkillLevel] = useState(20);
  const [useNNUE, setUseNNUE] = useState(true);
  const [showAdvanced, setShowAdvanced] = useState(false);

  const handleSkillChange = (level: number) => {
    setSkillLevel(level);
    setOption('SkillLevel', String(level));
  };

  const handleNNUEToggle = (enabled: boolean) => {
    setUseNNUE(enabled);
    setOption('UseNNUE', String(enabled));
  };

  const handleNewGame = () => {
    stopEngine();
    newGame();
  };

  if (!initialized) return null;

  return (
    <div className="flex items-center gap-4">
      <div className="flex items-center gap-2">
        <label className="text-sm text-ui-muted">Strength:</label>
        <select
          value={skillLevel}
          onChange={(e) => handleSkillChange(Number(e.target.value))}
          className="px-2 py-1 text-sm bg-ui-panel border border-gray-700 rounded text-ui-text"
        >
          {[0, 5, 10, 15, 20].map((level) => (
            <option key={level} value={level}>
              Level {level}
            </option>
          ))}
        </select>
      </div>

      <label className="flex items-center gap-2 text-sm cursor-pointer">
        <input
          type="checkbox"
          checked={useNNUE}
          onChange={(e) => handleNNUEToggle(e.target.checked)}
          className="w-4 h-4 accent-ui-accent rounded"
        />
        NNUE
      </label>

      <button
        onClick={handleNewGame}
        className="px-3 py-1 text-sm bg-ui-accent text-white rounded hover:opacity-90 transition-opacity"
      >
        New Game
      </button>

      <button
        onClick={() => setShowAdvanced(!showAdvanced)}
        className="px-3 py-1 text-sm bg-gray-700 text-white rounded hover:bg-gray-600 transition-colors"
      >
        {showAdvanced ? 'Hide' : 'Advanced'}
      </button>
    </div>
  );
}