#pragma once

#include "FrameCadastro.h"

// Categorias dos produtos, em arvore: cada uma pode ficar dentro de outra. O caminho completo,
// como em "Roupas > Camisetas", e montado aqui, e muda tambem nas de baixo quando um nome muda.
class FrameCadastroCategoria : public FrameCadastro
{
public:
    FrameCadastroCategoria(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AntesDeGravar(Json& registro) override;
    void AoGravar(const Json& registro) override;
    void AntesDeExcluir(const Json& registro) override;
    void AntesDeRestaurar(const Json& registro) override;

private:
    // O caminho das que ficam abaixo desta, em todos os niveis, tambem das excluidas, que podem voltar.
    void AcertarAbaixo(const wxString& id, const wxString& caminho);
    // Caminho da categoria, ou vazio se ela nao existir ou estiver excluida.
    wxString CaminhoDe(const wxString& id);
};
