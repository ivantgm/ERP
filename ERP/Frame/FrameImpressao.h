#pragma once

#include "ClassDesenho.h"
#include "FrameBasico.h"
#include <wx/cmndata.h>
#include <wx/scrolwin.h>
#include <memory>
#include <vector>

// Mostra um documento, como o DANFE, com as paginas uma embaixo da outra, e dela se imprime ou salva em PDF.
//
// Nao e o wxPrintPreview porque ele precisa de uma impressora instalada, e mostra uma pagina de cada vez.
class FrameImpressao : public FrameBasico<wxDialog>
{
public:
    // "arquivo" e o nome sugerido para o PDF.
    FrameImpressao(wxWindow* parent, std::unique_ptr<ClassDesenho> desenho, const wxString& arquivo);

private:
    const std::unique_ptr<ClassDesenho> desenho;
    const wxString arquivo;
    double escala = 0;      // pontos da tela por milimetro
    bool na_largura = true; // o zoom acompanha a janela
    std::vector<wxBitmap> paginas; // no zoom atual; a que ainda nao apareceu esta vazia
    wxScrolledCanvas* m_tela;
    wxStaticText* m_lblPagina;

    wxSize TamanhoDaPagina(void) const;
    int AltoDaPagina(int pagina) const; // na tela sem a rolagem
    const wxBitmap& Pagina(int pagina);
    void Zoom(double nova);
    void AjustarLargura(void);
    void Pintar(wxPaintEvent& event);
    void MostrarPagina(void); // "Pagina 2 de 4"
    void Imprimir(void);
    void SalvarPDF(void);
};
