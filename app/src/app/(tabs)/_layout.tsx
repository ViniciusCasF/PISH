import { Redirect, router } from 'expo-router';
import { Tabs } from 'expo-router/js-tabs';
import { ActivityIndicator, Pressable, Text, View, type ColorValue } from 'react-native';
import { useAuth } from '../../spotify/AuthContext';
import { useTransfers } from '../../transfers/TransfersContext';
import { useTheme } from '../../ui/theme';

function TabIcon({ glyph, color }: { glyph: string; color: ColorValue }) {
  return <Text style={{ fontSize: 20, color }}>{glyph}</Text>;
}

export default function TabsLayout() {
  const t = useTheme();
  const auth = useAuth();
  const { tasks } = useTransfers();

  if (!auth.ready) {
    return (
      <View style={{ flex: 1, alignItems: 'center', justifyContent: 'center', backgroundColor: t.bg }}>
        <ActivityIndicator color={t.accent} />
      </View>
    );
  }
  if (!auth.loggedIn) return <Redirect href="/login" />;

  const active = tasks.filter((x) => x.state !== 'done' && x.state !== 'error').length;
  const settingsButton = () => (
    <Pressable onPress={() => router.push('/ajustes')} hitSlop={12} accessibilityLabel="Ajustes" style={{ paddingHorizontal: 16 }}>
      <Text style={{ fontSize: 20, color: t.text }}>⚙</Text>
    </Pressable>
  );

  return (
    <Tabs screenOptions={{ tabBarActiveTintColor: t.accent, headerRight: settingsButton }}>
      <Tabs.Screen name="index" options={{ title: 'Biblioteca', tabBarIcon: ({ color }) => <TabIcon glyph="♫" color={color} /> }} />
      <Tabs.Screen name="busca" options={{ title: 'Busca', tabBarIcon: ({ color }) => <TabIcon glyph="⌕" color={color} /> }} />
      <Tabs.Screen
        name="downloads"
        options={{
          title: 'Downloads',
          tabBarBadge: active ? active : undefined,
          tabBarIcon: ({ color }) => <TabIcon glyph="⤓" color={color} />,
        }}
      />
      <Tabs.Screen name="dispositivo" options={{ title: 'Pulseira', tabBarIcon: ({ color }) => <TabIcon glyph="⌚" color={color} /> }} />
    </Tabs>
  );
}
