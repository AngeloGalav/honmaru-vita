// The Vita's films from the disc's, with FFmpeg's libraries and x264 linked in: what packer/films.sh has the program ffmpeg do, with
// the same settings, and straight from the disc, without files in between.

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <memory>
#include <mutex>
#include <thread>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/opt.h>
}

#include "packer/steps.h"
#include "video/movie_stream.h"

using namespace t4r;

namespace {

constexpr AVRational kField{1001, 30000}; // how long a picture stays
constexpr int kSoundFrame = 1024;

struct Free {
    void operator()(AVCodecContext* c) const { avcodec_free_context(&c); }
    void operator()(AVCodecParserContext* p) const { av_parser_close(p); }
    void operator()(AVFrame* f) const { av_frame_free(&f); }
    void operator()(AVPacket* p) const { av_packet_free(&p); }
    void operator()(AVFormatContext* f) const {
        if (f->pb)
            avio_closep(&f->pb);
        avformat_free_context(f);
    }
};
template <class T> using Own = std::unique_ptr<T, Free>;

struct Error {
    std::string what;
};
int good(int r, const char* what) {
    if (r >= 0)
        return r;
    char why[AV_ERROR_MAX_STRING_SIZE] = {};
    av_strerror(r, why, sizeof why);
    throw Error{std::string(what) + ": " + why};
}
template <class T> T* have(T* p, const char* what) { return p ? p : throw Error{std::string(what) + " is missing"}; }

class Film {
public:
    Film(const Disc& disc, const video::MovieInfo& m, const std::string& to) : disc_(disc), m_(m), to_(to) {}

    // more(bytes of the disc's done): false to stop.
    bool make(const std::function<bool(u64)>& more) {
        const u64 blocks = disc_.index()[m_.record].size / video::kMovieBlockBytes;
        video::MovieAudioDecoder sound;
        decoder_.reset(have(avcodec_alloc_context3(have(avcodec_find_decoder(AV_CODEC_ID_MPEG2VIDEO), "the MPEG-2 decoder")), "memory"));
        decoder_->thread_count = 1;
        good(avcodec_open2(decoder_.get(), nullptr, nullptr), "the MPEG-2 decoder");
        const Own<AVCodecParserContext> parser(have(av_parser_init(AV_CODEC_ID_MPEG2VIDEO), "the MPEG-2 parser"));
        for (u64 k = 0; k < blocks; k++) {
            Bytes b = disc_.read_record_range(m_.record, k * video::kMovieBlockBytes, video::kMovieBlockBytes);
            if (b.size() < video::kMovieBlockBytes)
                throw Error{"The disc image is not complete"};
            sound.decode(ByteSpan(b).subspan(video::kMovieVideoBytes), pcm_);
            if (k == 0) // as many pictures as there is sound for
                most_ = s64(pcm_.size() / 2 * blocks) * kField.den / (s64(video::kMovieSampleRate) * kField.num);
            b.resize(video::kMovieVideoBytes), b.resize(video::kMovieVideoBytes + AV_INPUT_BUFFER_PADDING_SIZE);
            for (size_t at = 0; at < video::kMovieVideoBytes;)
                at += size_t(parse(parser.get(), b.data() + at, int(video::kMovieVideoBytes - at)));
            if (!more(video::kMovieBlockBytes))
                return false;
        }
        parse(parser.get(), nullptr, 0);
        decode(nullptr);
        if (!video_)
            throw Error{"no pictures"};
        encode(video_.get(), nullptr, 0);
        // The sound, no longer than the pictures.
        const s64 samples = std::min<s64>(s64(pcm_.size() / 2), shown_ * kField.num * video::kMovieSampleRate / kField.den) / kSoundFrame * kSoundFrame;
        const Own<AVFrame> f(have(av_frame_alloc(), "memory"));
        for (s64 at = 0; at < samples; at += kSoundFrame) {
            f->format = AV_SAMPLE_FMT_FLTP, f->nb_samples = kSoundFrame, f->sample_rate = video::kMovieSampleRate, f->pts = at;
            good(av_channel_layout_copy(&f->ch_layout, &audio_->ch_layout), "the sound");
            good(av_frame_get_buffer(f.get(), 0), "memory");
            for (int c = 0; c < 2; c++)
                for (int i = 0; i < kSoundFrame; i++)
                    reinterpret_cast<float*>(f->data[c])[i] = float(pcm_[size_t(at + i) * 2 + size_t(c)]) / 32768.0f;
            encode(audio_.get(), f.get(), 1);
            av_frame_unref(f.get());
        }
        encode(audio_.get(), nullptr, 1);
        good(av_write_trailer(out_.get()), "Cannot write the film");
        good(avio_closep(&out_->pb), "Cannot write the film");
        return true;
    }

private:
    int parse(AVCodecParserContext* parser, const u8* from, int n) {
        u8* d = nullptr;
        int size = 0;
        const int used = good(av_parser_parse2(parser, decoder_.get(), &d, &size, from, n, AV_NOPTS_VALUE, AV_NOPTS_VALUE, 0), "the film");
        if (size) {
            good(av_new_packet(packet_.get(), size), "memory");
            std::copy_n(d, size, packet_->data);
            decode(packet_.get());
            av_packet_unref(packet_.get());
        }
        return used;
    }

    void decode(const AVPacket* p) {
        if (const int r = avcodec_send_packet(decoder_.get(), p); r != AVERROR_INVALIDDATA)
            good(r, "a picture of the film");
        for (;;) {
            const int r = avcodec_receive_frame(decoder_.get(), picture_.get());
            if (r == AVERROR(EAGAIN) || r == AVERROR_EOF)
                return;
            good(r, "a picture of the film");
            const s64 k = pictures_++;
            if (k >= m_.first_frame && (m_.end_frame <= 0 || k < m_.end_frame) && shown_ < most_) {
                if (!video_)
                    begin(*picture_);
                picture_->pts = shown_++, picture_->pict_type = AV_PICTURE_TYPE_NONE, picture_->duration = 1;
                encode(video_.get(), picture_.get(), 0);
            }
            av_frame_unref(picture_.get());
        }
    }

    void begin(const AVFrame& first) {
        AVFormatContext* f = nullptr;
        good(avformat_alloc_output_context2(&f, nullptr, "mp4", to_.c_str()), "the film's file");
        out_.reset(f);
        const bool global = f->oformat->flags & AVFMT_GLOBALHEADER;
        const AVCodec* const x264 = have(avcodec_find_encoder_by_name("libx264"), "x264");
        video_.reset(have(avcodec_alloc_context3(x264), "memory"));
        AVCodecContext& v = *video_;
        v.width = first.width, v.height = first.height, v.pix_fmt = AV_PIX_FMT_YUV420P, v.sample_aspect_ratio = first.sample_aspect_ratio;
        v.color_range = first.color_range, v.color_primaries = first.color_primaries, v.color_trc = first.color_trc, v.colorspace = first.colorspace;
        v.chroma_sample_location = first.chroma_location;
        v.time_base = kField, v.framerate = {kField.den, kField.num};
        v.thread_count = 4, v.level = 31, v.refs = 2, v.max_b_frames = 2, v.gop_size = 60, v.rc_max_rate = v.rc_buffer_size = 2000000;
        good(av_opt_set(v.priv_data, "preset", "slow", 0), "x264"), good(av_opt_set(v.priv_data, "profile", "high", 0), "x264"), good(av_opt_set(v.priv_data, "crf", "21", 0), "x264");
        const AVCodec* const aac = have(avcodec_find_encoder(AV_CODEC_ID_AAC), "the AAC encoder");
        audio_.reset(have(avcodec_alloc_context3(aac), "memory"));
        AVCodecContext& a = *audio_;
        a.sample_fmt = AV_SAMPLE_FMT_FLTP, a.sample_rate = video::kMovieSampleRate, a.time_base = {1, video::kMovieSampleRate}, a.bit_rate = 128000;
        av_channel_layout_default(&a.ch_layout, 2);
        for (AVCodecContext* c : {&v, &a}) {
            if (global)
                c->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
            good(avcodec_open2(c, c->codec, nullptr), c->codec->name);
            AVStream* const s = have(avformat_new_stream(f, nullptr), "memory");
            good(avcodec_parameters_from_context(s->codecpar, c), "the film's file");
            s->time_base = c->time_base;
            if (c == &v)
                s->sample_aspect_ratio = v.sample_aspect_ratio, s->avg_frame_rate = v.framerate;
        }
        f->max_interleave_delta = 0; // the sound comes last; the file has them side by side all the same
        good(avio_open(&f->pb, to_.c_str(), AVIO_FLAG_WRITE), "Cannot write the film");
        AVDictionary* how = nullptr;
        av_dict_set(&how, "movflags", "+faststart", 0), av_dict_set(&how, "video_track_timescale", "30000", 0);
        const int r = avformat_write_header(f, &how);
        av_dict_free(&how);
        good(r, "Cannot write the film");
    }

    void encode(AVCodecContext* c, const AVFrame* f, int stream) {
        good(avcodec_send_frame(c, f), c->codec->name);
        const Own<AVPacket> p(have(av_packet_alloc(), "memory"));
        for (;;) {
            const int r = avcodec_receive_packet(c, p.get());
            if (r == AVERROR(EAGAIN) || r == AVERROR_EOF)
                return;
            good(r, c->codec->name);
            p->stream_index = stream;
            if (stream == 0)
                p->duration = 1;
            av_packet_rescale_ts(p.get(), c->time_base, out_->streams[stream]->time_base);
            good(av_interleaved_write_frame(out_.get(), p.get()), "Cannot write the film");
        }
    }

    const Disc& disc_;
    const video::MovieInfo m_;
    const std::string to_;
    Own<AVFormatContext> out_;
    Own<AVCodecContext> decoder_, video_, audio_;
    Own<AVFrame> picture_{av_frame_alloc()};
    Own<AVPacket> packet_{av_packet_alloc()};
    std::vector<s16> pcm_;
    s64 pictures_ = 0, shown_ = 0, most_ = 0;
};

} // namespace

std::string honmaru::make_films(const Disc& disc, const std::string& folder, const Tell& tell) {
    namespace fs = std::filesystem;
    av_log_set_level(AV_LOG_ERROR);
    struct One {
        video::MovieInfo m;
        std::string to;
        u64 bytes;
    };
    std::vector<One> films;
    u64 all = 0;
    for (int k = 0; k < video::kMovieCount; k++) {
        One f;
        if (std::string none; !video::movie_info(disc, k, f.m, none))
            continue; // one of the table's rows has no film
        char name[16];
        std::snprintf(name, sizeof name, "/%02d.mp4", k);
        f.to = folder + name, f.bytes = disc.index()[f.m.record].size / video::kMovieBlockBytes * video::kMovieBlockBytes;
        std::error_code bad;
        if (fs::file_size(f.to, bad) > 0 && !bad)
            continue; // from a run before; a film has its name only once it is whole
        all += f.bytes, films.push_back(f);
    }
    std::sort(films.begin(), films.end(), [](const One& a, const One& b) { return a.bytes > b.bytes; }); // the long ones first: all end together
    std::atomic<size_t> next{0};
    std::atomic<u64> done{0};
    std::atomic<bool> stop{false};
    std::mutex lock;
    std::string wrong;
    std::vector<std::thread> hands;
    for (unsigned k = 0; k < std::thread::hardware_concurrency() / 4 + 1; k++)
        hands.emplace_back([&] {
            for (size_t i; !stop && (i = next++) < films.size();) {
                const One& f = films[i];
                const std::string part = f.to + ".part";
                std::string why;
                std::error_code bad;
                try {
                    const bool whole = Film(disc, f.m, part).make([&](u64 n) {
                        if (!tell(double(done += n) / double(all)))
                            stop = true;
                        return !stop;
                    });
                    if (whole)
                        fs::rename(part, f.to);
                    else
                        why = kStopped;
                } catch (const Error& e) {
                    why = e.what;
                } catch (const std::exception& e) {
                    why = e.what();
                }
                if (why.empty())
                    continue;
                fs::remove(part, bad);
                stop = true;
                const std::lock_guard l(lock);
                if (wrong.empty() || wrong == kStopped)
                    wrong = why == kStopped ? why : "Film " + fs::path(f.to).stem().string() + ": " + why;
            }
        });
    for (std::thread& t : hands)
        t.join();
    return wrong;
}
