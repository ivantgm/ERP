# wxPdfDocument no ERP

Biblioteca que grava os PDFs (DANFE e carta de correção). Só a `ClassDesenho` a usa.

- Versão 1.5.0, de https://github.com/utelle/wxpdfdoc, commit `b050c62`, de dezembro de 2026. Licença do wxWidgets (`LICENCE.txt`), que permite o uso em programa comercial.
- Os arquivos estão como vieram. Não mude nada neles, para poder trocar pela versão nova.
- Ficaram de fora, porque o ERP não usa e pedem outras bibliotecas: os códigos de barras (`pdfbarcode*`, com a zint) e as fontes WOFF2 (`src/woff/woff2converter.cpp`, com a woff2 e a brotli). O `src/woff/sem_woff2.cpp`, que é do ERP, ocupa o lugar do segundo.
- No Windows, é o projeto `wxpdfdoc` da `ERP.sln`, uma biblioteca estática. No Linux, o `CMakeLists.txt` do ERP a compila.

Para atualizar: copie `src` e `include` da versão nova por cima, tire de novo os arquivos acima, ponha os que surgirem no `wxpdfdoc.vcxproj` e mude a versão aqui.
