FROM gcc:13.3.0-bookworm@sha256:1d71f0f3450214bef38fe09e6f610fb6cca90cf97b43f4ce845bfc32a4168818

WORKDIR /workspace

# The benchmark uses only source already present in this build context.
# There is no clone, download, package installation, or network access in a run.
COPY src/ src/
COPY third-parties/mcl/ third-parties/mcl/
COPY bench/sso_benchmark.cc bench/sso_benchmark.cc

RUN mkdir -p bench/build \
    && c++ -std=c++17 -O3 -DNDEBUG -Wall -Wextra \
      -DMCL_DONT_USE_XBYAK \
      -DMCL_DONT_USE_OPENSSL \
      -DMCL_USE_VINT \
      -DMCL_SIZEOF_UNIT=8 \
      -DMCL_VINT_64BIT_PORTABLE \
      -DMCL_VINT_FIXED_BUFFER \
      -DMCL_MAX_BIT_SIZE=384 \
      -I/workspace/src \
      -I/workspace/third-parties/mcl/include \
      bench/sso_benchmark.cc \
      src/ps-encoding.cc \
      src/ps-requester.cc \
      src/ps-signer.cc \
      src/ps-verifier.cc \
      third-parties/mcl/src/fp.cpp \
      -o bench/build/sso_benchmark

ENTRYPOINT ["/workspace/bench/build/sso_benchmark"]
