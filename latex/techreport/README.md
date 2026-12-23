# OpenNPU technical report

Build from the repository root with **make submodules** and **make report** using latexmk, pdfLaTeX, BibTeX and the packages in the pinned preprint template. The build searches the local manuscript first. It reads the shared preamble and GitHub artwork from the template without writing into that repository. Auxiliary files go to build/techreport/.

The [nine-page report](OpenNPU.pdf) describes the chip at RTL revision [10a412a](https://github.com/roisincrtai/open-npu/commit/10a412a). It separates cycle counts from analytical projections and lists physical evaluation criteria for the VPK180, Agilex 7 M-Series and HAPS-200. FPGA and ASIC verification remain pending.
