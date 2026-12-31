# share\_ptr

A smart pointer that supports concurrent operations and implements automatic memory garbage‑collection management for C\+\+\.

#### Introduction

This project defines the smart pointer `share_ptr`\. As an extended template class of `std::shared_ptr`, `share_ptr` supports concurrent operations and provides automatic memory garbage‑collection management for C\+\+ smart pointers\.

#### Software Architecture

The `share_ptr` smart pointer allocates a control block for the data object it manages\. This control block keeps track of reference relationships for the data object\. Traversing these control blocks enables memory reclamation for objects with circular references\. While garbage collection is running, if references are deleted or moved, the design draws inspiration from **dumpster**: it marks the control blocks of referenced data objects as still in use, allowing application logic and garbage‑collection routines to execute concurrently\.

#### Installation Guide

1. Install GCC and Make\. GCC must support the POSIX environment and C\+\+11 or later standards\.

2. Run `make` in the directory containing the Makefile\.

3. The build generates the dynamic‑link library `libshare_ptr.so` and prints execution output from test cases\.

#### Usage Instructions

1. Include the header `share_ptr.h` in your C\+\+ source file: `#include "share_ptr.h"`\.

2. Use `std::share_ptr` to manage data objects in C\+\+ source code\. Use `std::make_share` to create data objects\. Directly creating objects containing member variables of type `std::share_ptr` via `new` will throw an exception\. Invoke `std::gc::scan` to trigger garbage‑collection\.

3. Append the linker flag `-lshare_ptr` to your compile command\.

#### Contributing

1. The project is currently in the testing phase\. Feedback and suggestions are welcome\.

