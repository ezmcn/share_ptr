# share\_ptr

#### Introduction

This project defines the smart pointer `share_ptr`\. As an extended template class of `std::shared_ptr`, `share_ptr` supports concurrent operations and provides automatic memory garbage‑collection management for C\+\+ smart pointers\.

#### Software Architecture

The smart pointer `share_ptr` creates a control block for the data object it manages\. The control block keeps track of reference relationships of the data object\. By traversing control blocks, memory reclamation for objects with circular references can be achieved\. When triggering garbage collection, a snapshot of control blocks is taken, so business program logic can run concurrently with the garbage‑collection process\.

#### Installation Guide

1. On a Linux environment, install gcc and make\. The gcc version must support C\+\+11 or newer standards\.

2. Run `make` in the directory containing the Makefile\.

3. The compilation generates the dynamic shared library `libshare_ptr.so` and prints the execution output of test cases\.

#### Usage Instructions

1. Include the header file `"share_ptr.h"` in your C\+\+ source file: `#include "share_ptr.h"`\.

2. Use `std::share_ptr` in C\+\+ source code to create and manage data objects; use `std::make_share` as the creation function\. Invoke the memory garbage‑collection feature via `std::gc::scan`\.

3. Append the `-lshare_ptr` flag to your compilation command\.

#### Contributing

1. This project is currently in the testing phase\. Feedback and suggestions are welcome\.

