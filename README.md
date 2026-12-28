# share\_ptr

A smart pointer that supports concurrent operations and implements automatic memory garbage‑collection management for C\+\+\.

#### Introduction

This project defines the smart pointer `share_ptr`\. As an extended template class of `std::shared_ptr`, `share_ptr` supports concurrent operations and delivers automatic memory garbage‑collection management for C\+\+ smart pointers\.

#### Software Architecture

The `share_ptr` smart pointer allocates a control block for the data object it manages\. This control block keeps track of reference relationships of the data object\. Traversing control blocks enables memory reclamation for objects with circular references\. Drawing on the dumpster design, during garbage‑collection execution, when references are deleted or moved, the control blocks of referenced data objects are marked as in‑use\. This allows application logic and garbage‑collection to run concurrently\.

#### Installation Guide

1. Install gcc and make\. The gcc version must support the POSIX environment and C\+\+11 or later standards\.

2. Run `make` in the directory containing the Makefile\.

3. The compilation generates the dynamic‑link library file `libshare_ptr.so` and prints the execution output of test cases\.

#### Usage Instructions

1. Include the header file `"share_ptr.h"` in your C\+\+ source file: `#include "share_ptr.h"`\.

2. Use `std::share_ptr` in C\+\+ source code to create and manage data objects; the creation function is `std::make_share`\. Invoke the memory garbage‑collection via the function `std::gc::scan`\.

3. Append the `-lshare_ptr` flag to your compile command\.

#### Contributing

1. This project is still in the testing phase\. Feedback and suggestions are welcome\.

