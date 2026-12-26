# Third-party notices

`character_light.dll` contains code from the components below. The plugin itself is under the license in `LICENSE`.

| Component | License | Copyright |
| --- | --- | --- |
| CPS SDK 1.2.0, API and C++ helpers | MIT | (c) 2026 n0ted |
| nlohmann/json 3.12.0 | MIT | (c) 2013-2025 Niels Lohmann |
| UTF-8 decoder, in nlohmann/json | MIT | (c) 2008-2009 Björn Hoehrmann |
| Grisu2 implementation, in nlohmann/json | MIT | (c) 2009 Florian Loitsch |
| Zig 0.14.1, compiler-rt | MIT | (c) Zig contributors |
| musl, math functions ported to Zig's compiler-rt | MIT | (c) 2005-2020 Rich Felker, et al. |
| MinGW-w64 runtime | ZPL 2.1 | (c) 2009-2013 by the mingw-w64 project |
| gdtoa, in the MinGW-w64 runtime | gdtoa license | (C) 1998-2001 by Lucent Technologies |

It also contains parts of LLVM's libc++, libc++abi and libunwind, under the Apache License 2.0 with LLVM Exceptions
(https://llvm.org/LICENSE.txt).

## MIT License (CPS SDK, nlohmann/json, Zig, musl)

Each component above is under the MIT License with its own copyright line from the table.

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

The `COPYRIGHT` file of musl adds, about the math functions:

> Much of the math library code (src/math/* and src/complex/*) is
> Copyright © 1993,2004 Sun Microsystems or
> Copyright © 2003-2011 David Schultz or
> Copyright © 2003-2009 Steven G. Kargl or
> Copyright © 2003-2009 Bruce D. Evans or
> Copyright © 2008 Stephen L. Moshier or
> Copyright © 2017-2018 Arm Limited
> and labelled as such in comments in the individual source files. All
> have been licensed under extremely permissive terms.

## Zope Public License 2.1 (MinGW-w64 runtime)

Copyright (c) 2009 - 2013 by the mingw-w64 project

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

   1. Redistributions in source code must retain the accompanying copyright
      notice, this list of conditions, and the following disclaimer.
   2. Redistributions in binary form must reproduce the accompanying
      copyright notice, this list of conditions, and the following disclaimer
      in the documentation and/or other materials provided with the
      distribution.
   3. Names of the copyright holders must not be used to endorse or promote
      products derived from this software without prior written permission
      from the copyright holders.
   4. The right to distribute this software or to use it for any purpose does
      not give you the right to use Servicemarks (sm) or Trademarks (tm) of
      the copyright holders.  Use of them is covered by separate agreement
      with the copyright holders.
   5. If any files are modified, you must cause the modified files to carry
      prominent notices stating that you changed the files and the date of
      any change.

Disclaimer

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS ``AS IS'' AND ANY EXPRESSED
OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO
EVENT SHALL THE COPYRIGHT HOLDERS BE LIABLE FOR ANY DIRECT, INDIRECT,
INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA,
OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE,
EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

## gdtoa

The author of this software is David M. Gay.

Copyright (C) 1998-2001 by Lucent Technologies
All Rights Reserved

Permission to use, copy, modify, and distribute this software and
its documentation for any purpose and without fee is hereby
granted, provided that the above copyright notice appear in all
copies and that both that the copyright notice and this
permission notice and warranty disclaimer appear in supporting
documentation, and that the name of Lucent or any of its entities
not be used in advertising or publicity pertaining to
distribution of the software without specific, written prior
permission.

LUCENT DISCLAIMS ALL WARRANTIES WITH REGARD TO THIS SOFTWARE,
INCLUDING ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS.
IN NO EVENT SHALL LUCENT OR ANY OF ITS ENTITIES BE LIABLE FOR ANY
SPECIAL, INDIRECT OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER
IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION,
ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE OF
THIS SOFTWARE.
