# Remote play without PyroWave

The player, 2026-12-07 (Fedora desktop): PyroWave turned out to be only for very high
bandwidth, so it is not wanted.

## Design

- Remote play codes its pictures with the hardware codecs only (AV1, HEVC, H.264: VA-API on Linux,
  MediaCodec on Android, VideoToolbox on macOS); PyroWave is removed: its codec backend, its place
  in the rate planner and the guest's checks, its third-party build and pin, and its packaging.
- Every guest platform needs a hardware decoder before PyroWave leaves it. Windows guests decode
  with PyroWave alone today, so Windows gains a hardware decoder (Media Foundation H.264/HEVC)
  first.

## State

- Not built.
