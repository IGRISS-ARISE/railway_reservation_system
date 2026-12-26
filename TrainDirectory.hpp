#ifndef TRAINDIRECTORY_HPP
#define TRAINDIRECTORY_HPP

#include <vector>
#include <unordered_map>
#include <map>
#include <string>
#include <algorithm>
#include "Train.hpp"
#include "Utils.hpp"
#include "Exceptions.hpp"

namespace Railway {

class TrainDirectory {
    std::vector<Train> trains;
    std::unordered_map<int, int> byNumber; // trainNumber -> index
    
    // NEW: Optimized search indices
    std::multimap<std::string, int> bySource;      // lowercase source -> index
    std::multimap<std::string, int> byDestination; // lowercase destination -> index

public:
    // Set trains and rebuild all indices
    void setTrains(const std::vector<Train> &ts) {
        trains = ts;
        rebuildIndices();
    }

    // Get all trains (const reference)
    const std::vector<Train>& getTrains() const { 
        return trains; 
    }

    // Find train by number (const version for reading)
    const Train* findByNumber(int trainNumber) const {
        auto it = byNumber.find(trainNumber);
        if (it == byNumber.end()) return nullptr;
        return &trains[it->second];
    }

    // Find train by number (mutable version for SeatManager)
    Train* findByNumberMutable(int trainNumber) {
        auto it = byNumber.find(trainNumber);
        if (it == byNumber.end()) return nullptr;
        return &trains[it->second];
    }
    
    // NEW: Optimized search by route (uses indices)
    std::vector<const Train*> findByRoute(const std::string &source, 
                                          const std::string &destination) const {
        std::vector<const Train*> matches;
        
        std::string srcLower = Utils::toLower(source);
        std::string dstLower = Utils::toLower(destination);
        
        // Get trains matching source
        std::vector<int> sourceMatches;
        auto srcRange = bySource.equal_range(srcLower);
        for (auto it = srcRange.first; it != srcRange.second; ++it) {
            sourceMatches.push_back(it->second);
        }
        
        // Filter by destination
        auto dstRange = byDestination.equal_range(dstLower);
        std::set<int> destSet;
        for (auto it = dstRange.first; it != dstRange.second; ++it) {
            destSet.insert(it->second);
        }
        
        // Find intersection
        for (int idx : sourceMatches) {
            if (destSet.count(idx) > 0) {
                matches.push_back(&trains[idx]);
            }
        }
        
        return matches;
    }
    
    // NEW: Search with partial matching (for user queries)
    std::vector<const Train*> searchByRoute(const std::string &source, 
                                            const std::string &destination) const {
        std::vector<const Train*> matches;
        
        std::string srcLower = Utils::toLower(source);
        std::string dstLower = Utils::toLower(destination);
        
        for (const auto &t : trains) {
            std::string trainSrc = Utils::toLower(t.getSource());
            std::string trainDst = Utils::toLower(t.getDestination());
            std::string trainSrcState = Utils::toLower(t.getSourceState());
            std::string trainDstState = Utils::toLower(t.getDestState());
            
            bool srcMatch = (trainSrc.find(srcLower) != std::string::npos || 
                            trainSrcState.find(srcLower) != std::string::npos);
            bool dstMatch = (trainDst.find(dstLower) != std::string::npos || 
                            trainDstState.find(dstLower) != std::string::npos);
            
            if (srcMatch && dstMatch) {
                matches.push_back(&t);
            }
        }
        
        return matches;
    }
    
    // Get total number of trains
    size_t size() const {
        return trains.size();
    }
    
    // Check if directory is empty
    bool empty() const {
        return trains.empty();
    }

private:
    // Rebuild all search indices
    void rebuildIndices() {
        byNumber.clear();
        bySource.clear();
        byDestination.clear();
        
        for (int i = 0; i < static_cast<int>(trains.size()); ++i) {
            const Train& t = trains[i];
            
            // Index by train number
            byNumber[t.getTrainNumber()] = i;
            
            // Index by source (lowercase for case-insensitive search)
            std::string srcLower = Utils::toLower(t.getSource());
            bySource.insert({srcLower, i});
            
            // Also index by source state
            std::string srcStateLower = Utils::toLower(t.getSourceState());
            if (srcStateLower != srcLower) {
                bySource.insert({srcStateLower, i});
            }
            
            // Index by destination
            std::string dstLower = Utils::toLower(t.getDestination());
            byDestination.insert({dstLower, i});
            
            // Also index by destination state
            std::string dstStateLower = Utils::toLower(t.getDestState());
            if (dstStateLower != dstLower) {
                byDestination.insert({dstStateLower, i});
            }
        }
    }
};

} // namespace Railway

#endif
