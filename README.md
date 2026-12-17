# HuffmanCompressor

A C++17 and Qt 6 lossless file compression tool built around Huffman coding, a custom array-based Min-Heap, bit-level `.huf` archive serialization, and an interactive desktop GUI.

**Author:** Muhammad Abdullah

---

## Features

- **Custom DSA Core (`src/`):**
  - 256-bucket byte frequency counter (`Frequency`)
  - Deterministic array-backed `MinHeap` with insertion-order tie-breaking
  - Prefix-free `HuffmanTree` builder and DFS code generator
  - Custom `.huf` binary header with magic bytes (`HUF`), original byte length, and symbol frequency table
  - MSB-first `BitWriter` / `BitReader` with strict padding and truncation checks
- **Qt 6 Desktop GUI (`gui/`):**
  - Compress and decompress files with drag-and-drop (`DropZone`) and collision-safe naming (`OutputNaming`)
  - **Code Explorer:** Interactive `QGraphicsView` Huffman tree and per-byte code table
  - **Archive Inspector:** Inspect `.huf` headers, symbol frequencies, and compression ratios without extracting
  - **Dashboard, History & Settings:** Run metrics, recent activity log, and persistent theme/output preferences
- **Deliverables (`deliverables/`):**
  - [HuffmanCompressor_Demo.mp4](deliverables/HuffmanCompressor_Demo.mp4)
  - [HuffmanCompressor_Report.pdf](deliverables/HuffmanCompressor_Report.pdf)

---

## Screenshots

| Dashboard | Compress |
|---|---|
| ![Dashboard](screenshots/dashboard.png) | ![Compress](screenshots/compress.png) |

| Archive Inspector | Code Explorer |
|---|---|
| ![Code Explorer](screenshots/code_explorer.png) | ![Archive Inspector](screenshots/archive_inspector.png) |

---

## Build & Run (Windows / MSYS2 UCRT64)

### Prerequisites
- MSYS2 (`UCRT64`) with `gcc`/`g++`, `cmake`, `ninja`, and `qt6-base`

### Configure & Build
```powershell
cmake -B build -G Ninja -DCMAKE_PREFIX_PATH=C:/msys64/ucrt64
cmake --build build
```

### Run the GUI
```powershell
.\build\huffman-gui.exe
```

### Run the Test Suite
```powershell
ctest --test-dir build --output-on-failure
```

All 10 CTest targets (`heap_order`, `tree_shape`, `codes_dfs`, `header_format`, `bits_packing`, `compress_file`, `randomised_roundtrip`, `decompress_roundtrip`, `archive_validation`, `gui_smoke`) pass.

---

## Project Structure

```text
HuffmanCompressor/
├── src/            # Core C++17 Huffman engine (MinHeap, HuffmanTree, BitWriter/Reader, Compressor)
├── gui/            # Qt 6 Widgets application and pages
├── tests/          # 10 unit, randomised round-trip, validation, and GUI smoke tests
├── samples/        # Sample text, binary, and BMP test files
├── screenshots/    # Qt 6 GUI screenshots
├── deliverables/   # Demo video and PDF report
├── CMakeLists.txt
└── LICENSE         # MIT License
```

---

## License

Released under the [MIT License](LICENSE).
