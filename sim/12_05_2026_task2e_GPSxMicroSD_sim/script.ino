uint64_t now_ms() {
  struct timeval tv;
  gettimeofday(&tv, NULL);
  return (uint64_t)tv.tv_sec * 1000ULL + tv.tv_usec / 1000;
}

void print_records() {
  for(int i = 0; i < NODE_COUNT; i++) {
    Serial.printf("node=%u ts=%llu speed=%.2f dir=%.1f\n",
                  records[i].node_id, records[i].timestamp,
                  records[i].wind_speed, records[i].wind_direction);
  }
}

