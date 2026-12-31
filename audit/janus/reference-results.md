# JANUS reference modem sample exchange

The pinned [JANUS reference implementation](https://github.com/janus-uw/reference/tree/f9f63a3831fe4feb5ac28fbbb2d2ff127f2b5415) identifies itself as 3.0.5 and emits packet version 3. On 31 December 2026 its unmodified C transmitter emitted a mono 48 kHz, 16-bit PCM recording of `3210000000000055`, using preset 1 (11,520 Hz center, 4,160 Hz bandwidth and 6.25 ms chips). The reference receiver independently acquired that recording and reported the same bytes and a valid CRC. The offline blind monitor in `tracking.py` acquired the reference samples at sample 1,500 and recovered the same bytes when configured for the reference's zero-suffix convolutional profile. Its default prefix profile returned no frame.

For the reverse sample-level check, a separate Python adapter encodes the same bytes with eight trailing zero bits and renders its own passband WAV. The reference receiver reported the same bytes and valid CRC. This is a Python adapter exchange, **not an ARDORA native transmitter exchange**. In the native-profile control, the first frozen ARDORA version 4 vector, `4201020000000011`, was rendered as a WAV without changing its bins. The reference receiver triggered detection but reported no packet. This establishes that this particular unadapted sample did not complete the exchange. It does not isolate a unique cause or establish compatibility across versions. The installed ARDORA library was not invoked in this sample-level experiment. No acoustic channel, noise, clock drift, cargo, or physical hardware was tested.

Install CMake, a C compiler and FFTW3 development headers. Run the following commands from the repository root.

```sh
mkdir -p out/janus-reference
git clone https://github.com/janus-uw/reference.git out/janus-reference/reference
git -C out/janus-reference/reference checkout --detach f9f63a3831fe4feb5ac28fbbb2d2ff127f2b5415
cmake -S out/janus-reference/reference/c -B out/janus-reference/build \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
  -DCMAKE_INSTALL_PREFIX="$PWD/out/janus-reference/install"
cmake --build out/janus-reference/build -j4
cmake --install out/janus-reference/build
python3 audit/janus/reference_exchange.py
```

The script requires NumPy and SciPy, verifies the reference checkout is clean and pinned, runs both reference programs, checks the recorded packet and CRC, and tests the blind monitor and adapter. It writes the reference WAV, its equivalent little-endian float32 samples (`reference.f32`), the adapter and frozen-vector WAVs, and full transmitter/receiver logs under `out/janus-reference/`. Optional `--input PATH --expected HEX` tests another mono S16 WAVE through the reference receiver. The `janus-rx` process can exit successfully without decoding a packet, so the script checks its reported packet and CRC rather than relying on its exit status.

The recorded build used GCC 15.2.0, CMake 4.2.3 and FFTW 3.3.10. CMake, its runtime dependency and FFTW development files were extracted locally from Ubuntu packages because they were not installed system-wide. GCC emitted warnings in the upstream reference, including an out-of-bounds warning in `janus_codecs_reset`. The reference source was unchanged. The receiver's diagnostic SNR was `-nan` on the clean self-recording, so no SNR claim follows from this exchange.
