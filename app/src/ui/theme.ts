import { useColorScheme } from 'react-native';

const light = {
  bg: '#F7F7F8',
  card: '#FFFFFF',
  text: '#16161A',
  muted: '#6B6B76',
  border: '#E3E3E8',
  accent: '#1E7F5C',
  accentText: '#FFFFFF',
  danger: '#C0392B',
  warn: '#B7791F',
};

const dark: typeof light = {
  bg: '#0F0F12',
  card: '#1A1A1F',
  text: '#F2F2F5',
  muted: '#9A9AA5',
  border: '#2A2A31',
  accent: '#3DBB8A',
  accentText: '#0F0F12',
  danger: '#E5675A',
  warn: '#E0A84A',
};

export type Theme = typeof light;

export function useTheme(): Theme {
  return useColorScheme() === 'dark' ? dark : light;
}

export function formatBytes(n: number | null | undefined): string {
  if (n == null) return '—';
  if (n < 1024 * 1024) return `${(n / 1024).toFixed(0)} KB`;
  if (n < 1024 * 1024 * 1024) return `${(n / 1024 / 1024).toFixed(1)} MB`;
  return `${(n / 1024 / 1024 / 1024).toFixed(2)} GB`;
}

export function formatDuration(ms: number | undefined): string {
  if (!ms) return '';
  const s = Math.round(ms / 1000);
  return `${Math.floor(s / 60)}:${String(s % 60).padStart(2, '0')}`;
}
