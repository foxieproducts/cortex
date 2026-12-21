// SPDX-License-Identifier: MPL-2.0
// Copyright (c) Foxie Products, LLC
import 'package:flutter/material.dart';

void main() {
  runApp(const CortexHelloApp());
}

class CortexHelloApp extends StatelessWidget {
  const CortexHelloApp({super.key});

  @override
  Widget build(BuildContext context) {
    return const MaterialApp(
      debugShowCheckedModeBanner: false,
      home: Scaffold(body: Center(child: Text('hello world!'))),
    );
  }
}
