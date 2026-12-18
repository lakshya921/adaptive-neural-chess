export interface TrainingExample {
  position: any;
  side_to_move: 'white' | 'black';
  policy_target: Float32Array | number[];
  value_target: number;
  game_result: 'white' | 'black' | 'draw' | 'ongoing';
  depth: number;
  timestamp: number;
}

export interface TrainingConfig {
  buffer_size: number;
  batch_size: number;
  epochs: number;
  learning_rate: number;
  lr_decay: number;
  lr_decay_steps: number;
  weight_decay: number;
  beta1: number;
  beta2: number;
  epsilon: number;
  checkpoint_interval: number;
  validation_interval: number;
  validation_split: number;
}

export interface SelfPlayConfig {
  num_games: number;
  max_moves: number;
  temperature: number;
  temp_decay: number;
  temp_decay_moves: number;
  search_depth: number;
  search_nodes: number;
  use_dirichlet: boolean;
  dirichlet_alpha: number;
  dirichlet_epsilon: number;
}

export interface TrainingStats {
  bufferSize: number;
  steps: number;
  modelVersion: number;
  currentEpoch?: number;
  totalEpochs?: number;
  selfPlayGames?: number;
  selfPlayProgress?: number;
  loss?: number;
  isTraining: boolean;
  lastUpdate: number;
}

export interface ModelInfo {
  version: number;
  weights: Float32Array;
  timestamp: number;
  trainingExamples: number;
  selfPlayGames: number;
  validationLoss: number;
}