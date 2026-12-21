// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC

import 'dart:typed_data';

/// Framing used by OTA control and reverse status Objects. The consumer
/// selects the channel identifiers and the maximum reassembled sizes.
abstract final class OtaFraming {
  static const int version = 1;
  static const int beginFlag = 1;
  static const int endFlag = 2;
  static const int _beginHeaderBytes = 4;
  static const int _continuationHeaderBytes = 2;
  static List<Uint8List> encodeControl(
    Uint8List control, {
    required int maximumBodyBytes,
    required int maximumControlBytes,
  }) {
    if (control.isEmpty ||
        control.length > maximumControlBytes ||
        control.length > 0xffff) {
      throw const FormatException('Invalid shared OTA control length.');
    }
    if (maximumBodyBytes < _beginHeaderBytes + 1) {
      throw const FormatException('Shared OTA Object body is too small.');
    }
    final List<Uint8List> fragments = <Uint8List>[];
    var offset = 0;
    var first = true;
    while (offset < control.length) {
      final int headerBytes = first
          ? _beginHeaderBytes
          : _continuationHeaderBytes;
      final int available = maximumBodyBytes - headerBytes;
      if (available <= 0) {
        throw const FormatException('Shared OTA Object body is too small.');
      }
      final int count = (control.length - offset).clamp(1, available);
      final bool last = offset + count == control.length;
      final Uint8List fragment = Uint8List(headerBytes + count);
      fragment[0] = version;
      fragment[1] = (first ? beginFlag : 0) | (last ? endFlag : 0);
      if (first) {
        ByteData.sublistView(
          fragment,
        ).setUint16(2, control.length, Endian.little);
      }
      fragment.setRange(headerBytes, fragment.length, control, offset);
      fragments.add(fragment);
      offset += count;
      first = false;
    }
    return fragments;
  }
}

/// Reassembles exact OTA status JSON carried by shared Object receipts.
///
/// Status is retained-latest data: a new begin fragment intentionally replaces
/// an incomplete older status (normally an obsolete progress update).
class OtaStatusAssembler {
  OtaStatusAssembler({required this.maximumStatusBytes});
  static const int version = OtaFraming.version;
  static const int beginFlag = OtaFraming.beginFlag;
  static const int endFlag = OtaFraming.endFlag;
  static const int _knownFlags = beginFlag | endFlag;
  static const int _beginHeaderBytes = OtaFraming._beginHeaderBytes;
  static const int _continuationHeaderBytes =
      OtaFraming._continuationHeaderBytes;
  final int maximumStatusBytes;

  final BytesBuilder _bytes = BytesBuilder(copy: false);
  int _expectedBytes = 0;

  void clear() {
    _bytes.clear();
    _expectedBytes = 0;
  }

  Uint8List? accept(Uint8List fragment) {
    try {
      if (fragment.length < 3 || fragment[0] != version) {
        throw const FormatException('Invalid shared OTA status fragment.');
      }
      final int flags = fragment[1];
      if ((flags & ~_knownFlags) != 0) {
        throw const FormatException('Unknown shared OTA status flags.');
      }
      final bool begins = (flags & beginFlag) != 0;
      final bool ends = (flags & endFlag) != 0;
      final int headerBytes = begins
          ? _beginHeaderBytes
          : _continuationHeaderBytes;
      if (fragment.length <= headerBytes || (!begins && _expectedBytes == 0)) {
        throw const FormatException(
          'Shared OTA status fragment is out of sequence.',
        );
      }
      if (begins) {
        clear();
        final int expected = ByteData.sublistView(
          fragment,
        ).getUint16(2, Endian.little);
        if (expected < 1 || expected > maximumStatusBytes) {
          throw const FormatException(
            'Invalid shared OTA status declared length.',
          );
        }
        _expectedBytes = expected;
      }
      if (fragment.length - headerBytes > _expectedBytes - _bytes.length) {
        throw const FormatException(
          'Shared OTA status exceeds its declared size.',
        );
      }
      _bytes.add(fragment.sublist(headerBytes));
      final int received = _bytes.length;
      if (received > _expectedBytes || ends != (received == _expectedBytes)) {
        throw const FormatException(
          'Shared OTA status length disagrees with its boundary.',
        );
      }
      if (!ends) return null;
      final Uint8List completed = _bytes.takeBytes();
      _expectedBytes = 0;
      return completed;
    } catch (_) {
      clear();
      rethrow;
    }
  }
}
