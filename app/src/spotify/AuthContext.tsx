// Login com o Spotify: OAuth 2.0 com PKCE, sem segredo no app.
// Os tokens ficam no SecureStore; o access token é renovado sozinho.
import {
  ResponseType,
  exchangeCodeAsync,
  makeRedirectUri,
  refreshAsync,
  useAuthRequest,
  type DiscoveryDocument,
} from 'expo-auth-session';
import { isRunningInExpoGo } from 'expo';
import Constants from 'expo-constants';
import * as WebBrowser from 'expo-web-browser';
import { createContext, useCallback, useContext, useEffect, useMemo, useRef, useState, type ReactNode } from 'react';
import { loadSecret, saveSecret } from '../lib/storage';
import { useSettings } from '../settings/SettingsContext';
import { SpotifyApi } from './api';

WebBrowser.maybeCompleteAuthSession();

/**
 * Endereço para onde o Spotify volta depois do login.
 * - Build de desenvolvimento ou final: soundwatch://spotify-auth (esquema do app.json).
 * - Expo Go: exp://<ip-do-computador>:8081/--/spotify-auth. O Expo Go não abre
 *   soundwatch://, e o makeRedirectUri às vezes devolve esse esquema mesmo no Expo Go
 *   (visto no SDK 58), então o endereço é montado aqui a partir do servidor do Metro.
 */
export function spotifyRedirectUri(): string {
  if (isRunningInExpoGo()) {
    const host = Constants.expoConfig?.hostUri ?? Constants.linkingUri?.replace(/^exps?:\/\//, '').replace(/\/.*$/, '');
    if (host) return `exp://${host.replace(/\/.*$/, '')}/--/spotify-auth`;
  }
  return makeRedirectUri({ native: 'soundwatch://spotify-auth', scheme: 'soundwatch', path: 'spotify-auth' });
}

export const runningInExpoGo = isRunningInExpoGo();

const discovery: DiscoveryDocument = {
  authorizationEndpoint: 'https://accounts.spotify.com/authorize',
  tokenEndpoint: 'https://accounts.spotify.com/api/token',
};

/** Só leitura: curtidas e playlists (privadas e colaborativas). */
const SCOPES = ['user-library-read', 'playlist-read-private', 'playlist-read-collaborative'];
const TOKENS_KEY = 'spotifyTokens';

interface Tokens {
  accessToken: string;
  refreshToken?: string;
  /** Epoch em ms. */
  expiresAt: number;
}

export interface SpotifyUser {
  id: string;
  displayName: string;
  product?: string;
}

interface AuthValue {
  ready: boolean;
  loggedIn: boolean;
  user: SpotifyUser | null;
  redirectUri: string;
  api: SpotifyApi;
  login: () => Promise<void>;
  logout: () => Promise<void>;
  /** Conclui o login a partir dos parâmetros da rota de retorno (spotify-auth). */
  completeFromRedirect: (params: { code?: string; state?: string; error?: string }) => Promise<void>;
  /** Último erro do login (também os que acontecem na rota de retorno). */
  authError: string | null;
  /** Login em andamento: o navegador abriu ou o código está sendo trocado. */
  authPending: boolean;
}

const Ctx = createContext<AuthValue | null>(null);

export function AuthProvider({ children }: { children: ReactNode }) {
  const { settings, loaded } = useSettings();
  const clientId = settings.spotifyClientId.trim();
  const redirectUri = useMemo(spotifyRedirectUri, []);

  const [request, , promptAsync] = useAuthRequest(
    { clientId: clientId || 'sem-client-id', scopes: SCOPES, redirectUri, usePKCE: true, responseType: ResponseType.Code },
    discovery,
  );

  const [tokens, setTokens] = useState<Tokens | null>(null);
  const [user, setUser] = useState<SpotifyUser | null>(null);
  const [ready, setReady] = useState(false);
  const tokensRef = useRef<Tokens | null>(null);
  const refreshing = useRef<Promise<string | null> | null>(null);

  const store = useCallback(async (t: Tokens | null) => {
    tokensRef.current = t;
    setTokens(t);
    await saveSecret(TOKENS_KEY, t ? JSON.stringify(t) : null);
  }, []);

  useEffect(() => {
    (async () => {
      const raw = await loadSecret(TOKENS_KEY);
      if (raw) {
        try {
          const t = JSON.parse(raw) as Tokens;
          tokensRef.current = t;
          setTokens(t);
        } catch {
          // token corrompido: pede login de novo
        }
      }
      setReady(true);
    })();
  }, []);

  const refresh = useCallback(async (): Promise<string | null> => {
    if (refreshing.current) return refreshing.current;
    const current = tokensRef.current;
    if (!current?.refreshToken || !clientId) return null;
    refreshing.current = (async () => {
      try {
        const r = await refreshAsync({ clientId, refreshToken: current.refreshToken }, discovery);
        const next: Tokens = {
          accessToken: r.accessToken,
          // O Spotify pode devolver um refresh token novo; se não vier, mantém o antigo.
          refreshToken: r.refreshToken ?? current.refreshToken,
          expiresAt: Date.now() + (r.expiresIn ?? 3600) * 1000,
        };
        await store(next);
        return next.accessToken;
      } catch {
        await store(null);
        setUser(null);
        return null;
      } finally {
        refreshing.current = null;
      }
    })();
    return refreshing.current;
  }, [clientId, store]);

  const getAccessToken = useCallback(async (): Promise<string> => {
    const t = tokensRef.current;
    if (!t) throw new Error('Entre com o Spotify primeiro.');
    if (t.expiresAt - 60_000 > Date.now()) return t.accessToken;
    const fresh = await refresh();
    if (!fresh) throw new Error('A sessão do Spotify expirou. Entre de novo.');
    return fresh;
  }, [refresh]);

  const api = useMemo(() => new SpotifyApi(getAccessToken, refresh), [getAccessToken, refresh]);

  useEffect(() => {
    if (!tokens || user) return;
    api
      .me()
      .then(setUser)
      .catch(() => undefined);
  }, [tokens, user, api]);

  // Pedido em andamento. No Android, o retorno do navegador às vezes chega só pela rota
  // spotify-auth (Expo Router), e o promptAsync termina como "dismiss": por isso a troca
  // do código pode partir de qualquer um dos dois caminhos, uma vez só por código.
  const pending = useRef<{ codeVerifier: string; state?: string; clientId: string } | null>(null);
  const usedCodes = useRef(new Set<string>());
  const [authError, setAuthError] = useState<string | null>(null);
  const [authPending, setAuthPending] = useState(false);

  const exchange = useCallback(
    async (code: string) => {
      const p = pending.current;
      if (!p || usedCodes.current.has(code)) return;
      usedCodes.current.add(code);
      setAuthPending(true);
      try {
        const r = await exchangeCodeAsync(
          { clientId: p.clientId, code, redirectUri, extraParams: { code_verifier: p.codeVerifier } },
          discovery,
        );
        await store({
          accessToken: r.accessToken,
          refreshToken: r.refreshToken,
          expiresAt: Date.now() + (r.expiresIn ?? 3600) * 1000,
        });
        pending.current = null;
        setUser(null);
        setAuthError(null);
      } catch (e) {
        const msg = e instanceof Error ? e.message : String(e);
        setAuthError(`Não deu para concluir o login (troca do código): ${msg}`);
        throw new Error(msg);
      } finally {
        setAuthPending(false);
      }
    },
    [redirectUri, store],
  );

  const describeAuthError = useCallback(
    (desc: string | undefined) =>
      desc === 'INVALID_CLIENT: Invalid redirect URI' || desc === 'Invalid redirect URI'
        ? `Cadastre este redirect URI no app do Spotify Developer: ${redirectUri}`
        : `O Spotify recusou o login: ${desc ?? 'erro desconhecido'}`,
    [redirectUri],
  );

  const completeFromRedirect = useCallback(
    async (params: { code?: string; state?: string; error?: string }) => {
      if (params.error) {
        setAuthError(describeAuthError(params.error));
        return;
      }
      if (!params.code) return;
      if (!pending.current) {
        // O app foi reaberto do zero pelo link: o código não serve sem o code_verifier.
        if (!tokensRef.current) setAuthError('O login foi interrompido. Toque em "Entrar com o Spotify" de novo.');
        return;
      }
      if (pending.current.state && params.state && params.state !== pending.current.state) {
        setAuthError('Resposta do Spotify não confere com o pedido (state). Tente de novo.');
        return;
      }
      await exchange(params.code).catch(() => undefined);
    },
    [exchange, describeAuthError],
  );

  const login = useCallback(async () => {
    if (!loaded) return;
    if (!clientId) throw new Error('Informe o Client ID do Spotify em Ajustes (ou no arquivo .env).');
    if (!request?.codeVerifier) throw new Error('O pedido de login ainda está sendo preparado. Tente de novo.');
    setAuthError(null);
    pending.current = { codeVerifier: request.codeVerifier, state: request.state, clientId: request.clientId };
    setAuthPending(true);
    let result;
    try {
      result = await promptAsync();
    } finally {
      setAuthPending(false);
    }
    if (result.type === 'success') {
      await exchange(result.params.code);
    } else if (result.type === 'error') {
      const desc = result.params?.error_description || result.error?.message || result.params?.error;
      const msg = describeAuthError(desc);
      setAuthError(msg);
      throw new Error(msg);
    }
    // "dismiss" ou "cancel": se o retorno chegou pela rota spotify-auth, ela conclui o login.
  }, [loaded, clientId, request, promptAsync, exchange, describeAuthError]);

  const logout = useCallback(async () => {
    await store(null);
    setUser(null);
  }, [store]);

  const value = useMemo<AuthValue>(
    () => ({
      ready: ready && loaded,
      loggedIn: !!tokens,
      user,
      redirectUri,
      api,
      login,
      logout,
      completeFromRedirect,
      authError,
      authPending,
    }),
    [ready, loaded, tokens, user, redirectUri, api, login, logout, completeFromRedirect, authError, authPending],
  );
  return <Ctx.Provider value={value}>{children}</Ctx.Provider>;
}

export function useAuth(): AuthValue {
  const v = useContext(Ctx);
  if (!v) throw new Error('useAuth fora do AuthProvider');
  return v;
}
