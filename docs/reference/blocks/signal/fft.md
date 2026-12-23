# FFT

The amplitude spectrum of the last N samples of u (pocketfft), and its strongest frequency. rate 0 reads the run clock's.

![The FFT block](fft-light.svg)

**Toolkit:** [[reference/blocks/signal/index|signal]] · **Type:** `fft`

## Description

Keeps the last `size` samples (64…1024) and outputs their amplitude spectrum and the strongest
bin's frequency. `window` is none, hann or hamming, and `rate` 0 reads the run clock's.

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal |  |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `magnitude` | numbers |  |
| `peak_hz` | signal |  |

## Parameters

| Parameter | Values | Default | Unit | Description |
| --- | --- | --- | --- | --- |
| `size` | `64`, `128`, `256`, `512`, `1024` | `256` |  |  |
| `window` | `none`, `hann`, `hamming` | `none` |  |  |
| `rate` | number | `0` | Hz |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |
