#include <string>
#include <vector>

std::string get_songs_path();
std::string get_assets_path();
bool ensure_storage(std::string new_base_path);
void cleanup_storage();
void remove_playlist(int playlist_name);
void remove_song(int song_id);
size_t get_next_available_song_id();
bool exists_playlist(int playlist_id);
bool exists_song(int song_id);
int create_new_playlist(int song_id);
std::string rename_playlist(int playlist_id, std::string new_playlist_name);
void add_to_playlist(int playlist_id, int song_id);
void remove_from_playlist(int playlist_id, int song_id);
std::string get_song_title(int song_id);
std::string get_song_artist(int song_id);
std::vector<int> get_all_playlists();
std::vector<int> get_playlist(int playlist_id);
std::vector<int> search_all_songs(const std::string& query);