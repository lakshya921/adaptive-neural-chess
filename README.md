# Adaptive Neural Chess Engine

A production-quality chess engine powered by neural networks with continuous learning capabilities. The engine plays chess, learns from games, improves through self-play, and can be deployed on Vercel.

## Features

- **Complete Chess Engine**: Bitboard-based board representation, legal move generation, full chess rules
- **Advanced Search**: Alpha-beta pruning, iterative deepening, transposition tables, PVS, quiescence search
- **Neural Network Evaluation**: NNUE-style efficient evaluation + policy/value networks
- **Continuous Learning**: Game recording, move analysis, self-play, model training
- **WebAssembly**: Compiled to WASM for browser execution with Web Workers
- **Modern Frontend**: Next.js + React + Tailwind CSS chess interface
- **Vercel Deployment**: Ready for production deployment

## Architecture

```
adaptive-chess/
├── engine/                 # C++20 chess engine
│   ├── include/           # Public headers
│   ├── src/
│   │   ├── board/         # Board representation, FEN, bitboards
│   │   ├── movegen/       # Legal move generation
│   │   ├── search/        # Alpha-beta, PVS, transposition table
│   │   ├── evaluation/    # Classical + NNUE evaluation
│   │   ├── neural/        # Policy/value networks, training
│   │   ├── training/      # Experience buffer, self-play, trainer
│   │   ├── storage/       # Persistent storage abstraction
│   │   └── uci/           # UCI protocol implementation
│   └── tests/             # Unit tests + perft validation
├── wasm/                  # WebAssembly build
│   ├── bindings/          # Emscripten bindings
│   └── scripts/           # Build scripts
└── frontend/              # Next.js application
    ├── app/               # App router pages
    ├── components/        # React components
    ├── hooks/             # Zustand stores
    └── lib/               # WASM loader
```

## Building

### Prerequisites

- CMake 3.20+
- C++20 compiler (GCC 11+, Clang 13+, MSVC 19.30+)
- Emscripten 3.1.50+ (for WebAssembly)
- Node.js 20+ (for frontend)

### Native Build

```bash
cd engine
mkdir build && cd build
cmake .. -DBUILD_TESTS=ON -DBUILD_UCI=ON
make -j$(nproc)
./adaptive-chess  # Run UCI engine
./test_board      # Run unit tests
```

### WebAssembly Build

```bash
source /path/to/emsdk/emsdk_env.sh
cd wasm/scripts
./build_wasm.sh
```

### Frontend Development

```bash
cd frontend
npm install
npm run dev  # Runs on http://localhost:3000
```

### Frontend Production Build

```bash
cd frontend
npm run build
npm start
```

## UCI Interface

The engine implements the UCI protocol:

```bash
./adaptive-chess
> uci
> isready
> ucinewgame
> position startpos
> go depth 15
```

Options:
- `Hash` (1-1024 MB): Transposition table size
- `Threads` (1-64): Search threads
- `UseNNUE` (true/false): Enable NNUE evaluation
- `UseNN` (true/false): Enable policy/value network
- `SkillLevel` (0-20): Playing strength
- `Contempt` (-100 to 100): Draw avoidance

## Neural Network

### Architecture

- **Input**: 18 planes × 8×8 (piece positions, side to move, castling, en passant)
- **Body**: Configurable residual blocks (default 4)
- **Policy Head**: 73×64 move probabilities
- **Value Head**: Single scalar [-1, 1] (win/draw/loss)

### Training

```cpp
// Add training example
TrainingExample ex;
ex.position = board.pos_;
ex.side_to_move = board.side_to_move();
ex.policy_target = policy_vector;  // 4672 moves
ex.value_target = 0.5f;            // Evaluation
trainer.add_example(ex);

// Train
trainer.train_epochs(10);
```

### Self-Play

```cpp
SelfPlayConfig config;
config.num_games = 100;
config.search_depth = 10;
config.temperature = 1.0f;

SelfPlay sp(config);
sp.set_network(network);
sp.generate_games(100, [&](const TrainingExample& ex) {
    trainer.add_example(ex);
});
```

## Continuous Learning Pipeline

1. **Game Recording**: Every game stored as PGN + metadata
2. **Move Analysis**: Engine analyzes human moves for blunders/mistakes
3. **Training Data**: Positions + evaluations → experience buffer
4. **Training**: Mini-batch Adam optimization
5. **Validation**: Holdout set evaluation
6. **Model Promotion**: New model replaces old if stronger
7. **Persistence**: Checkpoints saved to storage

## Deployment

### Vercel

1. Push to GitHub
2. Connect repository to Vercel
3. Configure environment variables
4. Deploy

Required Vercel environment variables:
- `VERCEL_TOKEN`
- `VERCEL_ORG_ID`
- `VERCEL_PROJECT_ID`

### Backend Training (Optional)

For intensive training, deploy a separate Python service:

```python
# training_service.py
from fastapi import FastAPI
import torch

app = FastAPI()

@app.post("/train")
async def train(data: TrainingData):
    # Large-scale training with PyTorch
    model = load_model()
    train_model(model, data)
    save_model(model)
    return {"status": "ok"}
```

## Testing

```bash
# Run all tests
cd engine/build
ctest --output-on-failure

# Run specific test
./test_board
./test_search
./test_neural
./test_perft
```

Perft validation ensures move generation correctness:
- Depth 1: 20 nodes
- Depth 2: 400 nodes
- Depth 3: 8,902 nodes
- Depth 4: 197,281 nodes

## Performance

Typical performance (native, single thread):
- ~2-5M NPS (nodes per second)
- Depth 15-20 in 1-2 seconds
- NNUE evaluation: ~1μs per position
- WASM: ~50-70% of native speed

## Configuration

Engine configuration via `SearchOptions`:
```cpp
SearchOptions opts;
opts.use_nnue = true;
opts.use_nn = false;
opts.hash_size = 64;  // MB
opts.threads = 4;
opts.skill_level = 20;
search.set_options(opts);
```

## Storage

Implements `Storage` interface for:
- Game history (PGN + metadata)
- Model checkpoints (weights + version)
- Player statistics
- Training statistics

File storage for local, IndexedDB for browser, Supabase/PostgreSQL for cloud.

## License

MIT License - See LICENSE file for details.

## Contributing

1. Fork the repository
2. Create feature branch
3. Add tests for new functionality
4. Ensure all tests pass
5. Submit pull request

## Roadmap

- [ ] Distributed self-play
- [ ] GPU-accelerated training
- [ ] Opening book integration
- [ ] Syzygy tablebase support
- [ ] Reinforcement learning (AlphaZero-style)
- [ ] Multi-language support