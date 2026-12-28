#pragma once

#include "FrameBasico.h"
#include <functional>

// Pede um texto de varias linhas, com um tamanho minimo e um maximo, como o motivo de um cancelamento.
class FrameTexto : public FrameBasico<wxDialog>
{
public:
    using Acao = std::function<bool(wxWindow* janela, const wxString& texto)>; // "janela" e esta, para as mensagens abrirem na frente dela

    // Fecha quando "acao" devolver true. Se ela devolver false ou lancar ERPException, o texto continua na tela.
    FrameTexto(wxWindow* parent, const wxString& titulo, const wxString& explicacao, const wxString& texto, const wxString& botao, size_t minimo,
        size_t maximo, const Acao& acao);

private:
    const size_t minimo, maximo;
    const Acao acao;
    wxTextCtrl* m_txtTexto;
    wxStaticText* m_lblTamanho;

    void MostrarTamanho(void);
    void Confirmar(void);
};
