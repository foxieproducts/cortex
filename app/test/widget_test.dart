// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC
import 'package:flutter_test/flutter_test.dart';
import 'package:cortex_hello/main.dart';

void main() {
  testWidgets('opens on the hello world! screen', (tester) async {
    await tester.pumpWidget(const CortexHelloApp());

    expect(find.text('hello world!'), findsOneWidget);
  });
}
