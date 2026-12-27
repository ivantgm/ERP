#pragma once

#include "TextCtrl.h"

// Arquivo guardado no banco, em hexadecimal nos dados. O texto so mostra o tamanho, e muda
// pelos botoes Escolher e Remover.
class FileCtrl : public wxPanel, public JSONCtrl
{
public:
    FileCtrl(wxWindow* parent, const Campo& campo, const Json& valor);

    // "nome (12 KB)"; vazio sem conteudo.
    static wxString TextoDoArquivo(const Json& valor, const wxString& nome);
    // Para a janela de escolher, com as "extensoes" da estrutura.
    static wxString Filtro(const Json& no, const wxString& nome);

    wxWindow* Janela(void) override { return this; }
    int Largura(void) const override { return 60; }
    bool Mudou(void) const override { return conteudo != Gravado(); }
    bool Vazio(void) const override { return TextoDoArquivo(conteudo, "x").empty(); }
    void Limpar(void) override;
    void PermitirEdicao(bool permitir) override;
    void SetFocus(void) override { m_txtArquivo->SetFocus(); }

protected:
    Json Ler(void) const override { return conteudo; }
    const Json& Conteudo(void) const { return conteudo; }
    // Le o arquivo escolhido, em hexadecimal. Lanca ERPException.
    virtual wxString Carregar(const wxString& arquivo) const;
    virtual void AoMudar(void) {} // o conteudo e outro

private:
    Json conteudo;
    TextCtrl* m_txtArquivo;
    wxButton* m_btnEscolher;
    wxButton* m_btnRemover;

    void Escolher(void);
    void SetConteudo(const Json& novo, const wxString& texto);
};
