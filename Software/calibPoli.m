%% ============================================================
%  Calibração polinomial 2D  —  E ≈ P(u, v)
%  u = log10(f[Hz]),  v = C (ganho bruto, dB)
%
%  Lê C0/E0, C1/E1, ... de um .txt (saída do main.ino),
%  ajusta UM polinômio por canal (L e R) e emite o
%  constexpr struct polyCalibGainCoeficients pronto p/ colar
%  em Analisis.cpp.
%
%  FORMATO DO .txt:  C<k> = [ f m1 [m2 [p1 [p2]]]; ... ]
%                    E<k> = [ ... ]   (um par por nível)
%
%  Colunas: 3 → freq, |L|, |R|
%           5 → freq, |L|, phiL, |R|, phiR
% ============================================================
clear; clc;

% ---------------- CONFIGURAÇÃO ----------------
FNAME   = 'medidas.txt';
DEG = 4

%=================== 0) Setar variáveis =======================
du      = DEG;  dv = DEG;  DEG_CPP = DEG;
% ================== 1) Ler blocos ============================
blocks = readTxtBlocks(FNAME);
fprintf('Encontrados %d blocos em "%s"\n', numel(blocks), FNAME);

% ================== 2) Organizar por índice k ================
maxk = max([blocks.idx]);
Cc = cell(1, maxk+1);
Ee = cell(1, maxk+1);
for b = blocks
    if strcmp(b.name, 'C'), Cc{b.idx+1} = b.mat;
    else,                   Ee{b.idx+1} = b.mat;
    end
end
valid = ~cellfun(@isempty, Cc) & ~cellfun(@isempty, Ee);
Cc = Cc(valid);  Ee = Ee(valid);
K  = numel(Cc);
fprintf('Pares válidos: %d\n', K);

% ================== 3) Verificar alinhamento de X ============
X = Cc{1}(:, 1);
for k = 2:K
    if size(Cc{k}, 1) ~= numel(X)
        error('Bloco %d tem %d linhas, esperado %d. Use Fi/Ff iguais.', k-1, size(Cc{k}, 1), numel(X));
    end
    if any(abs(Cc{k}(:, 1) - X) > 1e-3)
        error('Bloco %d tem frequências diferentes de C0.', k-1);
    end
    if size(Ee{k}, 1) ~= numel(X) || any(abs(Ee{k}(:, 1) - X) > 1e-3)
        error('Bloco E%d não alinhado com C%d.', k-1, k-1);
    end
end
X = X(2:end);

% ================== 4) Ajustar L e R =========================
ncols   = size(Cc{1}, 2);
chans   = {'L', 'R'};
nch     = numel(chans);
Cfit    = cell(1, nch);
norm    = zeros(nch, 4);   % [u0 us v0 vs]
stats   = struct('R2', 0, 'rmse', 0, 'pts', 0);

for c = 1:nch
    CH = chans{c};
    [colMag, ~] = pickChannelCols(ncols, CH);

    Y = zeros(numel(X), K);
    Z = zeros(numel(X), K);
    for k = 1:K
        Y(:, k) = Cc{k}(2:end, colMag);
        Z(:, k) = Ee{k}(2:end, colMag);
    end
    Y(~isfinite(Y)) = NaN;
    Z(~isfinite(Z)) = NaN;
    Y = mediaMovel(Y, 1);
    Z = mediaMovel(Z, 1);

    U = repmat(log10(X), 1, size(Y,2));  U = U(:);
    V = Y(:);  W = Z(:);
    mask = isfinite(U) & isfinite(V) & isfinite(W);
    U = U(mask);  V = V(mask);  W = W(mask);

    np = (du+1)*(dv+1);
    if numel(U) < np
        warning('Canal %s: %d pontos < %d coefs — subdeterminado!', CH, numel(U), np);
    end

    u0 = mean(U);  us = std(U);
    v0 = mean(V);  vs = std(V);
    Un = (U - u0)/us;
    Vn = (V - v0)/vs;

    A  = zeros(numel(Un), np);
    kk = 0;
    for i = 0:du
        for j = 0:dv
            kk = kk + 1;
            A(:,kk) = (Un.^i) .* (Vn.^j);
        end
    end
    coef = A \ W;
    Cmat = reshape(coef, dv+1, du+1).';

    Wfit = A * coef;
    res  = W - Wfit;
    R2   = 1 - sum(res.^2) / sum((W - mean(W)).^2);
    rmse = sqrt(mean(res.^2));

    Cfit{c} = Cmat;
    norm(c, :) = [u0, us, v0, vs];
    stats.R2   = max(stats.R2, R2);
    stats.rmse = max(stats.rmse, rmse);
    stats.pts  = max(stats.pts, numel(U));

    fprintf('Canal %s | pontos=%d | R²=%.4f | RMSE=%.3f dB\n', CH, numel(U), R2, rmse);

    % ---- plot (um por canal) ----
    Ug  = repmat(log10(X), 1, size(Y,2));
    Vg  = Y;
    Ugn = (Ug - u0)/us;   Vgn = (Vg - v0)/vs;
    Zg  = zeros(size(Ug));
    for i = 0:du
        for j = 0:dv
            Zg = Zg + Cmat(i+1,j+1) * (Ugn.^i) .* (Vgn.^j);
        end
    end
    figure;
    surf(Ug, Vg, Zg, 'FaceAlpha', 0.6, 'EdgeColor','none'); hold on;
    scatter3(Ug(:), Vg(:), Z(:), 8, Z(:), 'filled');
    xlabel('log_{10}(f[Hz])'); ylabel('C (dB)'); zlabel('E (dB)');
    title(sprintf('Canal %s | ajuste %dx%d  R^2=%.3f  RMSE=%.2f dB', CH, du, dv, R2, rmse));
    colorbar; shading interp; view(45,30);
end

% ================== 5) Teste de sanidade (Horner C++) ========
function z = horner(Cmat, DEG, u0, us, v0, vs, f, gc)
    u = (log10(f) - u0) / us;
    v = (gc     - v0) / vs;
    z = 0;  u_pow = 1;
    for i = 0:DEG
        inner = Cmat(i+1, DEG+1);
        for j = DEG-1:-1:0
            inner = inner * v + Cmat(i+1, j+1);
        end
        z     = z + u_pow * inner;
        u_pow = u_pow * u;
    end
end
for c = 1:nch
    ztest = horner(Cfit{c}, du, norm(c,1), norm(c,2), norm(c,3), norm(c,4), 1000, -20);
    fprintf('Teste %s: f=1000Hz, C=-20dB -> E_est=%.3f dB\n', chans{c}, ztest);
end

% ================== 6) SAÍDA constexpr struct ================
fprintf('\n');
fprintf('// =====================================================================\n');
fprintf('//  polyCalibGainCoeficients — ajuste %dx%d | pares=%d | R²≤%.4f | RMSE≤%.3f dB\n', du, dv, K, stats.R2, stats.rmse);
fprintf('//  Cole este bloco ANTES de polyCalibGain() em Analisis.cpp.\n');
fprintf('//  Requer C++17 (padrão do ESP-IDF).\n');
fprintf('// =====================================================================\n\n');

fprintf('constexpr struct {\n');
fprintf('  static constexpr int DEG = %d;\n\n', DEG_CPP);
fprintf('  double C[2][DEG+1][DEG+1] = {\n');
for c = 1:nch
    if c > 1, fprintf('    }, {\n'); else, fprintf('    {\n'); end
    Cmat = Cfit{c};
    for i = 1:du+1
        fprintf('      {');
        for j = 1:dv+1
            fprintf('% .6e', Cmat(i,j));
            if j <= dv, fprintf(','); end
        end
        fprintf(' }');
        if i <= du, fprintf(','); end
        fprintf('\n');
    end
end
fprintf('    }\n');
fprintf('  };\n\n');

fprintf('  double u0[2] = {%.4f, %.4f}, us[2] = {%.4f, %.4f};\n', norm(1,1), norm(2,1), norm(1,2), norm(2,2));
fprintf('  double v0[2] = {%.4f, %.4f}, vs[2] = {%.4f, %.4f};\n', norm(1,3), norm(2,3), norm(1,4), norm(2,4));
fprintf('} polyCalibGainCoeficients;\n');


%% ============================================================
%  FUNÇÕES LOCAIS
%% ============================================================
function OUT = mediaMovel(A, h)
    k   = ones(2*h+1);
    F   = isfinite(A);
    A0  = A;  A0(~F) = 0;
    num = conv2(A0,        k, 'same');
    den = conv2(double(F), k, 'same');
    OUT = num ./ den;
    OUT(den == 0) = NaN;
end

function blocks = readTxtBlocks(fname)
    fid = fopen(fname, 'r');
    if fid < 0, error('Não abriu "%s"', fname); end
    raw = fread(fid, inf, '*char')';
    fclose(fid);
    tok = regexp(raw, '([CE])(\d+)\s*=\s*\[([^\]]*)\]', 'tokens');
    blocks = struct('name', {}, 'idx', {}, 'mat', {});
    for k = 1:numel(tok)
        name = tok{k}{1};
        idx  = str2double(tok{k}{2});
        body = tok{k}{3};
        lines = strsplit(body, ';');
        mat = [];
        for l = 1:numel(lines)
            v = sscanf(lines{l}, '%f');
            if isempty(v), continue; end
            v = v(:)';
            if isempty(mat)
                mat = v;
            elseif numel(v) == size(mat, 2)
                mat(end+1, :) = v; %#ok<AGROW>
            else
                warning('Bloco %s%d: linha %d col, esperado %d. Pulada.', name, idx, numel(v), size(mat,2));
            end
        end
        blocks(end+1).name = name; %#ok<AGROW>
        blocks(end).idx    = idx;
        blocks(end).mat    = mat;
    end
end

function [colMag, colPhs] = pickChannelCols(ncols, CH)
    switch ncols
        case 3
            if CH == 'L', colMag = 2; else, colMag = 3; end
            colPhs = [];
        case 5
            if CH == 'L', colMag = 2; colPhs = 3;
            else,         colMag = 4; colPhs = 5;
            end
        otherwise
            error('ncols=%d. Esperado 3 ou 5.', ncols);
    end
end